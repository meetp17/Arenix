
#include "../include/region_alloc.h"

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <vector>

using Clock = std::chrono::steady_clock;

constexpr size_t ALLOCATIONS = 100000;
constexpr size_t BLOCK_SIZE = 64;
constexpr int ROUNDS = 30;

int main()
{
    // Configure Arenix with a 16 MB initial capacity.
    ra_config_t config{};
    config.capacity = 16 * 1024 * 1024;

    ra_region_t *region = ra_create(&config);

    if (region == nullptr)
    {
        std::cerr << "Failed to create Arenix region.\n";
        return 1;
    }

    ra_warmup(region);

    // Store malloc pointers so we can free them later.
    std::vector<void *> pointers(ALLOCATIONS, nullptr);

    double arena_alloc_ns = 0;
    double arena_reset_ns = 0;
    double malloc_alloc_ns = 0;
    double malloc_free_ns = 0;

    ra_stats_t final_stats{};

    for (int round = 0; round < ROUNDS; round++)
    {

        // ---------------- ARENIX ----------------

        auto start = Clock::now();

        for (size_t i = 0; i < ALLOCATIONS; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                ra_alloc(region, BLOCK_SIZE, 16));

            if (p == nullptr)
            {
                std::cerr << "Arenix allocation failed.\n";
                ra_destroy(region);
                return 1;
            }

            p[0] = static_cast<unsigned char>(i);
        }

        auto end = Clock::now();

        arena_alloc_ns +=
            std::chrono::duration<double, std::nano>(end - start).count();

        // Capture statistics before resetting.
        if (round == ROUNDS - 1)
        {
            ra_get_stats(region, &final_stats);
        }

        start = Clock::now();

        ra_reset(region);

        end = Clock::now();

        arena_reset_ns +=
            std::chrono::duration<double, std::nano>(end - start).count();

        // ---------------- MALLOC ----------------

        start = Clock::now();

        for (size_t i = 0; i < ALLOCATIONS; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                std::malloc(BLOCK_SIZE));

            if (p == nullptr)
            {
                std::cerr << "malloc failed.\n";

                for (size_t j = 0; j < i; j++)
                {
                    std::free(pointers[j]);
                }

                ra_destroy(region);
                return 1;
            }

            p[0] = static_cast<unsigned char>(i);
            pointers[i] = p;
        }

        end = Clock::now();

        malloc_alloc_ns +=
            std::chrono::duration<double, std::nano>(end - start).count();

        start = Clock::now();

        for (size_t i = 0; i < ALLOCATIONS; i++)
        {
            std::free(pointers[i]);
        }

        end = Clock::now();

        malloc_free_ns +=
            std::chrono::duration<double, std::nano>(end - start).count();
    }

    // ---------------- RESULTS ----------------

    const double total_operations =
        static_cast<double>(ALLOCATIONS) * ROUNDS;

    double arena_per_alloc = arena_alloc_ns / total_operations;
    double malloc_per_alloc = malloc_alloc_ns / total_operations;

    double arena_reset_per_batch =
        arena_reset_ns / ROUNDS;

    double free_per_alloc =
        malloc_free_ns / total_operations;

    double arena_total_per_alloc =
        (arena_alloc_ns + arena_reset_ns) / total_operations;

    double malloc_total_per_alloc =
        (malloc_alloc_ns + malloc_free_ns) / total_operations;

    std::cout << "\n========== ARENIX BENCHMARK ==========\n";

    std::cout << "Allocations per round : " << ALLOCATIONS << '\n';
    std::cout << "Block size            : " << BLOCK_SIZE << " bytes\n";
    std::cout << "Rounds                : " << ROUNDS << '\n';

    std::cout << std::fixed << std::setprecision(2);

    std::cout << "\n--- Allocation speed ---\n";
    std::cout << "Arenix ra_alloc       : "
              << arena_per_alloc << " ns/allocation\n";

    std::cout << "Standard malloc       : "
              << malloc_per_alloc << " ns/allocation\n";

    std::cout << "\n--- Release speed ---\n";
    std::cout << "Arenix ra_reset       : "
              << arena_reset_per_batch / 1000
              << " us/batch\n";

    std::cout << "Standard free         : "
              << free_per_alloc << " ns/allocation\n";

    std::cout << "\n--- Combined batch cost ---\n";
    std::cout << "Arenix alloc + reset  : "
              << arena_total_per_alloc << " ns/allocation\n";

    std::cout << "malloc + free         : "
              << malloc_total_per_alloc << " ns/allocation\n";

    std::cout << "\n--- Arenix memory statistics ---\n";
    std::cout << "Bytes requested       : "
              << final_stats.bytes_requested << '\n';

    std::cout << "Bytes used            : "
              << final_stats.bytes_used << '\n';

    std::cout << "Bytes reserved        : "
              << final_stats.bytes_reserved << '\n';

    std::cout << "Chunk count           : "
              << final_stats.chunk_count << '\n';

    std::cout << "======================================\n";

    ra_destroy(region);

    return 0;
}
