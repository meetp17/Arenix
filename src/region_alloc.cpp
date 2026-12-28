#include "region_alloc.h"

#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <algorithm>

namespace
{

    constexpr size_t DEFAULT_CAPACITY = 1024 * 1024;
    constexpr uint64_t MARK_MAGIC = 0x4152454E49584D4Bull;

    struct Chunk
    {
        char *memory;
        size_t capacity;
        size_t used;
        Chunk *next;
    };

    uint64_t next_cookie = 1;

    bool power_of_two(size_t n)
    {
        return n != 0 && (n & (n - 1)) == 0;
    }

    size_t round_up(size_t n, size_t alignment)
    {
        if (n > SIZE_MAX - (alignment - 1))
            return 0;

        return (n + alignment - 1) & ~(alignment - 1);
    }

    Chunk *create_chunk(size_t capacity)
    {
        size_t actual = round_up(capacity, RA_MAX_ALIGN);

        if (actual == 0)
            return nullptr;

        Chunk *c = new (std::nothrow) Chunk{};

        if (!c)
            return nullptr;

        c->memory = static_cast<char *>(
            std::aligned_alloc(RA_MAX_ALIGN, actual));

        if (!c->memory)
        {
            delete c;
            return nullptr;
        }

        c->capacity = capacity;
        c->used = 0;
        c->next = nullptr;

        return c;
    }

    void destroy_chunk(Chunk *c)
    {
        if (!c)
            return;

        std::free(c->memory);
        delete c;
    }

} // namespace

struct ra_region
{
    Chunk *first;
    Chunk *current;

    size_t initial_capacity;
    uint64_t max_capacity;
    uint64_t bytes_requested;
    uint64_t bytes_used;
    uint64_t peak_bytes_used;
    uint64_t bytes_reserved;
    uint64_t slow_path_count;
    uint64_t chunk_count;

    uint64_t cookie;
    uint64_t generation;
    uint64_t mark_sequence;
};

extern "C"
{

    const char *ra_name(void)
    {
        return "Arenix";
    }

    uint32_t ra_api_version(void)
    {
        return RA_API_VERSION;
    }

    uint32_t ra_capabilities(void)
    {
        // Optional features will be enabled only after implementation.
        return 0;
    }

    ra_region_t *ra_create(const ra_config_t *cfg)
    {
        uint64_t requested_capacity =
            cfg && cfg->capacity ? cfg->capacity : DEFAULT_CAPACITY;

        uint64_t max_capacity =
            cfg ? cfg->max_capacity : 0;

        if (requested_capacity > SIZE_MAX)
            return nullptr;

        if (max_capacity != 0 &&
            (max_capacity < requested_capacity ||
             max_capacity > SIZE_MAX))
        {
            return nullptr;
        }

        size_t capacity = static_cast<size_t>(requested_capacity);

        if (capacity == 0 ||
            capacity > SIZE_MAX - (RA_MAX_ALIGN - 1))
        {
            return nullptr;
        }

        ra_region *r = new (std::nothrow) ra_region{};

        if (!r)
            return nullptr;

        Chunk *first = create_chunk(capacity);

        if (!first)
        {
            delete r;
            return nullptr;
        }

        r->first = first;
        r->current = first;
        r->initial_capacity = capacity;
        r->max_capacity = max_capacity;

        r->bytes_requested = 0;
        r->bytes_used = 0;
        r->peak_bytes_used = 0;
        r->slow_path_count = 0;

        r->chunk_count = 1;
        r->bytes_reserved =
            sizeof(ra_region) + sizeof(Chunk) +
            round_up(capacity, RA_MAX_ALIGN);

        r->cookie = next_cookie++;
        r->generation = 1;
        r->mark_sequence = 0;

        return r;
    }

    void ra_destroy(ra_region_t *r)
    {
        if (!r)
            return;

        Chunk *c = r->first;

        while (c)
        {
            Chunk *next = c->next;
            destroy_chunk(c);
            c = next;
        }

        delete r;
    }

    void ra_warmup(ra_region_t *r)
    {
        // No additional allocation is required by this implementation.
        (void)r;
    }

    void *ra_alloc(ra_region_t *r, size_t size, size_t align)
    {
        if (!r)
            return nullptr;

        // The API specifies that alignment zero means alignment one.
        if (align == 0)
            align = 1;

        if (!power_of_two(align) || align > RA_MAX_ALIGN)
            return nullptr;

        Chunk *c = r->current;

        uintptr_t current =
            reinterpret_cast<uintptr_t>(c->memory + c->used);

        if (current > UINTPTR_MAX - (align - 1))
            return nullptr;

        uintptr_t aligned =
            (current + align - 1) &
            ~(static_cast<uintptr_t>(align) - 1);

        size_t padding = static_cast<size_t>(aligned - current);

        bool fits =
            padding <= c->capacity - c->used &&
            size <= c->capacity - c->used - padding;

        if (fits)
        {
            size_t consumed = padding + size;

            if (r->max_capacity != 0 &&
                consumed > r->max_capacity -
                               std::min<uint64_t>(r->bytes_used,
                                                  r->max_capacity))
            {
                return nullptr;
            }

            c->used += consumed;
            r->bytes_used += consumed;
            r->bytes_requested += size;

            r->peak_bytes_used =
                std::max(r->peak_bytes_used, r->bytes_used);

            return reinterpret_cast<void *>(aligned);
        }

        // Slow path: allocate another chunk.
        size_t needed;

        if (size > SIZE_MAX - (align - 1))
            return nullptr;

        needed = size + align - 1;

        size_t new_capacity = std::max(
            r->initial_capacity,
            needed);

        if (c->capacity <= SIZE_MAX / 2)
            new_capacity = std::max(new_capacity, c->capacity * 2);

        size_t abandoned = c->capacity - c->used;

        if (r->bytes_used > UINT64_MAX - abandoned)
            return nullptr;

        uint64_t base_used = r->bytes_used + abandoned;

        if (r->max_capacity != 0 &&
            (base_used > r->max_capacity ||
             size > r->max_capacity - base_used))
        {
            return nullptr;
        }

        Chunk *fresh = create_chunk(new_capacity);

        if (!fresh)
            return nullptr;

        uintptr_t base =
            reinterpret_cast<uintptr_t>(fresh->memory);

        uintptr_t new_aligned =
            (base + align - 1) &
            ~(static_cast<uintptr_t>(align) - 1);

        size_t new_padding =
            static_cast<size_t>(new_aligned - base);

        if (new_padding > fresh->capacity ||
            size > fresh->capacity - new_padding)
        {
            destroy_chunk(fresh);
            return nullptr;
        }

        // The old chunk's unused tail is now abandoned.
        c->used = c->capacity;

        c->next = fresh;
        r->current = fresh;

        size_t consumed = new_padding + size;
        fresh->used = consumed;

        r->bytes_used = base_used + consumed;
        r->bytes_requested += size;
        r->chunk_count++;

        r->bytes_reserved +=
            sizeof(Chunk) + round_up(new_capacity, RA_MAX_ALIGN);

        r->slow_path_count++;

        r->peak_bytes_used =
            std::max(r->peak_bytes_used, r->bytes_used);

        return reinterpret_cast<void *>(new_aligned);
    }

    void *ra_alloc_ex(ra_region_t *r, const ra_request_t *req)
    {
        if (!req)
            return nullptr;

        if (req->size > SIZE_MAX || req->align > SIZE_MAX)
            return nullptr;

        return ra_alloc(
            r,
            static_cast<size_t>(req->size),
            static_cast<size_t>(req->align));
    }

    void ra_free(ra_region_t *r, void *p, size_t size)
    {
        // Individual free is not supported in this version.
        (void)r;
        (void)p;
        (void)size;
    }

    ra_marker_t ra_mark(ra_region_t *r)
    {
        ra_marker_t marker{};

        if (!r)
            return marker;

        marker.opaque[0] = MARK_MAGIC;
        marker.opaque[1] = r->generation;
        marker.opaque[2] = r->cookie;
        marker.opaque[3] =
            static_cast<uint64_t>(
                reinterpret_cast<uintptr_t>(r->current));
        marker.opaque[4] = r->current->used;
        marker.opaque[5] = r->bytes_requested;
        marker.opaque[6] = r->bytes_used;
        marker.opaque[7] = ++r->mark_sequence;

        return marker;
    }

    void ra_rewind(ra_region_t *r, ra_marker_t marker)
    {
        if (!r || marker.opaque[0] != MARK_MAGIC)
            return;

        if (marker.opaque[1] != r->generation ||
            marker.opaque[2] != r->cookie ||
            marker.opaque[7] == 0 ||
            marker.opaque[7] > r->mark_sequence)
        {
            return;
        }

        Chunk *target = reinterpret_cast<Chunk *>(
            static_cast<uintptr_t>(marker.opaque[3]));

        // Verify that the marker's chunk still belongs to this region.
        Chunk *check = r->first;

        while (check && check != target)
            check = check->next;

        if (!check || marker.opaque[4] > target->capacity)
            return;

        Chunk *c = target->next;

        while (c)
        {
            Chunk *next = c->next;

            r->bytes_reserved -=
                sizeof(Chunk) + round_up(c->capacity, RA_MAX_ALIGN);

            r->chunk_count--;
            destroy_chunk(c);

            c = next;
        }

        target->next = nullptr;
        target->used = static_cast<size_t>(marker.opaque[4]);

        r->current = target;
        r->bytes_requested = marker.opaque[5];
        r->bytes_used = marker.opaque[6];

        // Invalidate markers created after this one.
        r->mark_sequence = marker.opaque[7];
    }

    void ra_reset(ra_region_t *r)
    {
        if (!r)
            return;

        Chunk *c = r->first->next;

        while (c)
        {
            Chunk *next = c->next;

            r->bytes_reserved -=
                sizeof(Chunk) + round_up(c->capacity, RA_MAX_ALIGN);

            destroy_chunk(c);
            c = next;
        }

        r->first->next = nullptr;
        r->first->used = 0;
        r->current = r->first;

        r->bytes_requested = 0;
        r->bytes_used = 0;
        r->chunk_count = 1;

        // Peak usage is intentionally preserved.
        r->generation++;
        r->mark_sequence = 0;
    }

    void ra_epoch_advance(ra_region_t *r)
    {
        // Epoch support is not enabled in this version.
        (void)r;
    }

    void ra_get_stats(const ra_region_t *r, ra_stats_t *out)
    {
        if (!out)
            return;

        std::memset(out, 0, sizeof(*out));
        if (!r)
            return;

        out->bytes_requested = r->bytes_requested;
        out->bytes_used = r->bytes_used;
        out->bytes_reserved = r->bytes_reserved;
        out->peak_bytes_used = r->peak_bytes_used;
        out->slow_path_count = r->slow_path_count;
        out->chunk_count = r->chunk_count;
    }

} // extern "C"