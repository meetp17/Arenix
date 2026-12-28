
#include "../include/region_alloc.h"

#include <chrono>
#include <cstdint>
#include <iostream>

using Clock = std::chrono::steady_clock;

void run_test(const char *label, uint64_t initial_capacity)
{
    constexpr size_t TOTAL_BYTES = 8 * 1024 * 1024;
    constexpr size_t BLOCK_SIZE = 64;
    constexpr int ROUNDS = 30;

    double total_reset_ns = 0.0;

    uint64_t before_chunks = 0;
    uint64_t after_chunks = 0;
    uint64_t before_reserved = 0;
    uint64_t after_reserved = 0;

    for (int round = 0; round < ROUNDS; ++round)
    {
        ra_config_t config{};
        config.capacity = initial_capacity;

        ra_region_t *region = ra_create(&config);
        if (!region)
        {
            std::cerr << "Failed to create region\n";
            return;
        }

        for (size_t i = 0; i < TOTAL_BYTES / BLOCK_SIZE; ++i)
        {
            if (!ra_alloc(region, BLOCK_SIZE, 16))
            {
                std::cerr << "Allocation failed\n";
                ra_destroy(region);
                return;
            }
        }

        ra_stats_t before{};
        ra_get_stats(region, &before);

        auto start = Clock::now();
        ra_reset(region);
        auto stop = Clock::now();

        total_reset_ns +=
            std::chrono::duration<double, std::nano>(stop - start).count();

        ra_stats_t after{};
        ra_get_stats(region, &after);

        before_chunks = before.chunk_count;
        after_chunks = after.chunk_count;
        before_reserved = before.bytes_reserved;
        after_reserved = after.bytes_reserved;

        ra_destroy(region);
    }

    std::cout << "\n"
              << label << "\n";
    std::cout << "Average reset time : "
              << total_reset_ns / ROUNDS << " ns\n";
    std::cout << "Chunks before reset: " << before_chunks << "\n";
    std::cout << "Chunks after reset : " << after_chunks << "\n";
    std::cout << "Reserved before    : " << before_reserved << " bytes\n";
    std::cout << "Reserved after     : " << after_reserved << " bytes\n";
}

int main()
{
    std::cout << "========== ARENIX RESET BENCHMARK ==========\n";

    run_test("A: 64 KB initial capacity (growth expected)",
             64 * 1024);

    run_test("B: 16 MB initial capacity (no growth expected)",
             16 * 1024 * 1024);

    std::cout << "\n============================================\n";
    return 0;
}
