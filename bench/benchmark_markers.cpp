
#include "../include/region_alloc.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>

using Clock = std::chrono::steady_clock;

constexpr int ROUNDS = 10000;
constexpr int ALLOCS_PER_ROUND = 32;
constexpr size_t BLOCK_SIZE = 64;

int main()
{
    ra_config_t config{};
    config.capacity = 16 * 1024 * 1024;

    ra_region_t *region = ra_create(&config);

    if (region == nullptr)
    {
        std::cerr << "Failed to create region.\n";
        return 1;
    }

    ra_warmup(region);

    double mark_total = 0;
    double allocation_total = 0;
    double rewind_total = 0;

    volatile std::uintptr_t checksum = 0;

    for (int round = 0; round < ROUNDS; round++)
    {

        // Create checkpoint.
        auto start = Clock::now();

        ra_marker_t marker = ra_mark(region);

        auto end = Clock::now();

        mark_total +=
            std::chrono::duration<double, std::nano>(
                end - start)
                .count();

        // Allocate memory after checkpoint.
        start = Clock::now();

        for (int i = 0; i < ALLOCS_PER_ROUND; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                ra_alloc(region, BLOCK_SIZE, 16));

            if (p == nullptr)
            {
                std::cerr << "Allocation failed.\n";
                ra_destroy(region);
                return 1;
            }

            p[0] = static_cast<unsigned char>(i);
            checksum += p[0];
        }

        end = Clock::now();

        allocation_total +=
            std::chrono::duration<double, std::nano>(
                end - start)
                .count();

        // Restore checkpoint.
        start = Clock::now();

        ra_rewind(region, marker);

        end = Clock::now();

        rewind_total +=
            std::chrono::duration<double, std::nano>(
                end - start)
                .count();
    }

    const double total_allocations =
        static_cast<double>(ROUNDS) * ALLOCS_PER_ROUND;

    std::cout << "\n========== ARENIX MARKER BENCHMARK ==========\n";

    std::cout << "Rounds              : " << ROUNDS << '\n';
    std::cout << "Allocations/round   : "
              << ALLOCS_PER_ROUND << '\n';

    std::cout << std::fixed << std::setprecision(2);

    std::cout << "\n--- Average timings ---\n";

    std::cout << "ra_mark             : "
              << mark_total / ROUNDS
              << " ns/checkpoint\n";

    std::cout << "ra_alloc            : "
              << allocation_total / total_allocations
              << " ns/allocation\n";

    std::cout << "ra_rewind           : "
              << rewind_total / ROUNDS
              << " ns/rewind\n";

    std::cout << "\n--- Total timings ---\n";

    std::cout << "All mark operations : "
              << mark_total / 1000 << " us\n";

    std::cout << "All rewind operations: "
              << rewind_total / 1000 << " us\n";

    std::cout << "\nChecksum            : "
              << checksum << '\n';

    std::cout << "=============================================\n";

    ra_destroy(region);

    return 0;
}
