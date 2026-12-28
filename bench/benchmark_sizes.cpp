
#include "../include/region_alloc.h"

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

using Clock = std::chrono::steady_clock;

constexpr size_t TARGET_BYTES = 8 * 1024 * 1024;
constexpr int ROUNDS = 10;

struct Result
{
    size_t block_size;
    size_t allocations;
    double arena_alloc_ns;
    double arena_reset_us;
    double malloc_alloc_ns;
    double malloc_free_ns;
    uint64_t bytes_used;
    uint64_t bytes_reserved;
    uint64_t chunks;
};

Result run_benchmark(size_t block_size)
{
    size_t count = TARGET_BYTES / block_size;

    ra_config_t config{};
    config.capacity = 16 * 1024 * 1024;

    ra_region_t *region = ra_create(&config);

    if (region == nullptr)
    {
        std::cerr << "Failed to create Arenix region.\n";
        std::exit(1);
    }

    ra_warmup(region);

    std::vector<void *> pointers(count, nullptr);

    double arena_alloc_total = 0;
    double arena_reset_total = 0;
    double malloc_alloc_total = 0;
    double malloc_free_total = 0;

    ra_stats_t stats{};

    for (int round = 0; round < ROUNDS; round++)
    {

        // -------- ARENIX ALLOCATION --------

        auto start = Clock::now();

        for (size_t i = 0; i < count; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                ra_alloc(region, block_size, 16));

            if (p == nullptr)
            {
                std::cerr << "Arenix allocation failed.\n";
                ra_destroy(region);
                std::exit(1);
            }

            p[0] = static_cast<unsigned char>(i);
        }

        auto end = Clock::now();

        arena_alloc_total +=
            std::chrono::duration<double, std::nano>(end - start).count();

        if (round == 0)
        {
            ra_get_stats(region, &stats);
        }

        // -------- ARENIX RESET --------

        start = Clock::now();

        ra_reset(region);

        end = Clock::now();

        arena_reset_total +=
            std::chrono::duration<double, std::micro>(end - start).count();

        // -------- MALLOC --------

        start = Clock::now();

        for (size_t i = 0; i < count; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                std::malloc(block_size));

            if (p == nullptr)
            {
                std::cerr << "malloc failed.\n";

                for (size_t j = 0; j < i; j++)
                {
                    std::free(pointers[j]);
                }

                ra_destroy(region);
                std::exit(1);
            }

            p[0] = static_cast<unsigned char>(i);
            pointers[i] = p;
        }

        end = Clock::now();

        malloc_alloc_total +=
            std::chrono::duration<double, std::nano>(end - start).count();

        // -------- FREE --------

        start = Clock::now();

        for (size_t i = 0; i < count; i++)
        {
            std::free(pointers[i]);
        }

        end = Clock::now();

        malloc_free_total +=
            std::chrono::duration<double, std::nano>(end - start).count();
    }

    double operations = static_cast<double>(count) * ROUNDS;

    Result result{
        block_size,
        count,
        arena_alloc_total / operations,
        arena_reset_total / ROUNDS,
        malloc_alloc_total / operations,
        malloc_free_total / operations,
        stats.bytes_used,
        stats.bytes_reserved,
        stats.chunk_count};

    ra_destroy(region);

    return result;
}

int main()
{
    const size_t sizes[] = {16, 64, 256, 1024, 4096};

    std::cout << "\n========== ARENIX SIZE BENCHMARK ==========\n";
    std::cout << "Target bytes per round : "
              << TARGET_BYTES << '\n';
    std::cout << "Rounds                 : "
              << ROUNDS << "\n\n";

    std::cout << std::left
              << std::setw(10) << "Block"
              << std::setw(12) << "Count"
              << std::setw(16) << "Arenix(ns)"
              << std::setw(16) << "malloc(ns)"
              << std::setw(16) << "free(ns)"
              << std::setw(16) << "reset(us)"
              << '\n';

    std::cout << "--------------------------------------------------------------------------\n";

    for (size_t size : sizes)
    {
        Result r = run_benchmark(size);

        std::cout << std::left << std::fixed
                  << std::setprecision(2)
                  << std::setw(10) << r.block_size
                  << std::setw(12) << r.allocations
                  << std::setw(16) << r.arena_alloc_ns
                  << std::setw(16) << r.malloc_alloc_ns
                  << std::setw(16) << r.malloc_free_ns
                  << std::setw(16) << r.arena_reset_us
                  << '\n';

        std::cout << "  Memory: used=" << r.bytes_used
                  << " reserved=" << r.bytes_reserved
                  << " chunks=" << r.chunks << '\n';
    }

    std::cout << "\n============================================\n";

    return 0;
}
