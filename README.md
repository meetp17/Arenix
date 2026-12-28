# Arenix — A Cache-Aware Region Allocator

Arenix is a region-based memory allocator implemented in C++17. It is designed to provide fast memory allocation through bump-pointer allocation, dynamic memory growth, checkpoints, and efficient region resets.

## Features

- **Fast allocation:** Uses bump-pointer allocation for efficient memory management.
- **Dynamic growth:** Allocates additional memory chunks when the current chunk is full.
- **Memory alignment:** Supports aligned allocations up to 4096 bytes.
- **Checkpoints:** Supports nested markers and rewind operations.
- **Region reset:** Reclaims allocated memory without destroying the entire region.
- **Allocation statistics:** Tracks requested, used, reserved, and peak memory.
- **Extended allocation:** Supports `ra_alloc_ex`.
- **Thread support:** Supports independent regions across multiple threads.

## Technology Stack

- Language: C++17
- Build system: CMake
- Compiler: GCC / Clang
- Environment: Linux / WSL Ubuntu
- Testing: Official Arenix conformance suite
- Version control: Git

## Project Structure

```text
arenix/
├── include/
│   └── region_alloc.h
├── src/
│   ├── region_alloc.cpp
│   └── region_alloc_backup.cpp
├── tests/
│   └── smoke.cpp
├── conformance/
│   ├── ra_hooks.c
│   ├── ra_hooks.h
│   ├── ra_test.c
│   └── run_conformance.sh
├── CMakeLists.txt
├── API_SPEC.md
├── README.md
└── DESIGN.md
```

## Build Instructions

Clone the repository:

```bash
git clone <your-repository-url>
cd arenix
```

Configure the project:

```bash
cmake -S . -B build
```

Build the static library:

```bash
cmake --build build
```

## Run the Smoke Test

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude \
src/region_alloc.cpp tests/smoke.cpp \
-o arenix_test

./arenix_test
```

## Run Official Conformance Tests

```bash
chmod +x conformance/run_conformance.sh
./conformance/run_conformance.sh .
```

The official test suite checks correctness, allocation integrity, alignment, memory growth, capacity limits, checkpoints, statistics, concurrency, fuzzing, and memory hygiene.

## Validation

Arenix successfully passed the official conformance suite in both:

- Release build
- AddressSanitizer and UndefinedBehaviorSanitizer build

**Result:** `CONFORMANT (both builds passed)`

## Project Domain

Systems Programming · Operating Systems · Computer Architecture · Memory Management

## Author

## Performance Benchmark

### Benchmark Configuration

| Parameter | Value |
|---|---:|
| Allocations per round | 100,000 |
| Allocation size | 64 bytes |
| Number of rounds | 30 |
| Total allocations | 3,000,000 |
| Arenix initial capacity | 16 MB |

### Initial Results

| Metric | Arenix | Standard allocator |
|---|---:|---:|
| Allocation time | 7.69 ns/allocation | 12.85 ns/allocation |
| Release time | 0.17 µs/batch | 12.07 ns/allocation |
| Combined batch cost | 7.69 ns/allocation | 24.92 ns/allocation |

### Memory Statistics

| Metric | Result |
|---|---:|
| Bytes requested | 6,400,000 |
| Bytes used | 6,400,000 |
| Bytes reserved | 16,777,352 |
| Chunk count | 1 |

### Initial Observation

In this benchmark workload, Arenix demonstrated lower allocation latency and substantially lower combined batch cost than the standard malloc/free approach.

Arenix benefits from bump-pointer allocation and bulk memory reset. The comparison uses different release strategies: one bulk reset for Arenix versus individual free operations for malloc.

These results are preliminary and specific to the tested machine and workload. Further repeated measurements and additional workloads are required before drawing general performance conclusions.