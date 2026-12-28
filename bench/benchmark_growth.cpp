
#include "../include/region_alloc.h"

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>

using Clock = std::chrono::steady_clock;

constexpr size_t BLOCK_SIZE = 64;
constexpr size_t TOTAL_BYTES = 8 * 1024 * 1024;
constexpr size_t ALLOCATIONS = TOTAL_BYTES / BLOCK_SIZE;
constexpr int ROUNDS = 10;

struct Result
{
    double allocation_ns;
    uint64_t bytes_used;
    uint64_t bytes_reserved;
    uint64_t chunks;
    uint64_t slow_paths;
};

Result run_test(uint64_t initial_capacity)
{
    double total_time = 0;
    ra_stats_t final_stats{};

    for (int round = 0; round < ROUNDS; round++)
    {
        ra_config_t config{};
        config.capacity = initial_capacity;

        ra_region_t *region = ra_create(&config);

        if (region == nullptr)
        {
            std::cerr << "Region creation failed.\n";
            std::exit(1);
        }

        ra_warmup(region);

        auto start = Clock::now();

        for (size_t i = 0; i < ALLOCATIONS; i++)
        {
            unsigned char *p = static_cast<unsigned char *>(
                ra_alloc(region, BLOCK_SIZE, 16));

            if (p == nullptr)
            {
                std::cerr << "Allocation failed.\n";
                ra_destroy(region);
                std::exit(1);
            }

            p[0] = static_cast<unsigned char>(i);
        }

        auto end = Clock::now();

        total_time +=
            std::chrono::duration<double, std::nano>(
                end - start)
                .count();

        if (round == ROUNDS - 1)
        {
            ra_get_stats(region, &final_stats);
        }

        ra_destroy(region);
    }

    return {
        total_time / (ROUNDS * ALLOCATIONS),
        final_stats.bytes_used,
        final_stats.bytes_reserved,
        final_stats.chunk_count,
        final_stats.slow_path_count};
}

void print_result(const char *name, const Result &r)
{
    std::cout << "\n"
              << name << '\n';

    std::cout << "Allocation time : "
              << r.allocation_ns << " ns/allocation\n";

    std::cout << "Bytes used      : "
              << r.bytes_used << '\n';

    std::cout << "Bytes reserved  : "
              << r.bytes_reserved << '\n';

    std::cout << "Chunk count     : "
              << r.chunks << '\n';

    std::cout << "Slow paths      : "
              << r.slow_paths << '\n';
}

int main()
{
    std::cout << std::fixed << std::setprecision(2);

    std::cout << "\n========== ARENIX GROWTH BENCHMARK ==========\n";

    std::cout << "Total allocation : "
              << TOTAL_BYTES << " bytes\n";

    std::cout << "Block size       : "
              << BLOCK_SIZE << " bytes\n";

    std::cout << "Rounds           : "
              << ROUNDS << '\n';

    Result small = run_test(64 * 1024);
    Result large = run_test(16 * 1024 * 1024);

    print_result("A: 64 KB initial capacity (growth expected)", small);
    print_result("B: 16 MB initial capacity (no growth expected)", large);

    std::cout << "\n=============================================\n";

    return 0;
}
