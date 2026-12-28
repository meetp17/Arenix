
#include "region_alloc.h"

#include <iostream>
#include <cstdint>

int main() {
    ra_region_t* region = ra_create(nullptr);

    if (region == nullptr) {
        std::cout << "Region creation failed!\n";
        return 1;
    }

    std::cout << "Region created successfully!\n";

    // Allocate 16 bytes
    void* p1 = ra_alloc(region, 16, 8);

    if (p1 == nullptr) {
        std::cout << "First allocation failed!\n";
        ra_destroy(region);
        return 1;
    }

    std::cout << "First allocation successful!\n";

    // Allocate another 32 bytes
    void* p2 = ra_alloc(region, 32, 16);

    if (p2 == nullptr) {
        std::cout << "Second allocation failed!\n";
        ra_destroy(region);
        return 1;
    }

    std::cout << "Second allocation successful!\n";

    // Check alignment
    if (reinterpret_cast<uintptr_t>(p2) % 16 == 0) {
        std::cout << "Alignment test passed!\n";
    } else {
        std::cout << "Alignment test failed!\n";
    }

    ra_destroy(region);

    std::cout << "Region destroyed successfully!\n";

    return 0;
}
