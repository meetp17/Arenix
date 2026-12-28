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



## Benchmark 2: Allocation Size Comparison

### Configuration

- Target allocation volume: 8 MiB per round
- Rounds: 10
- Initial Arenix capacity: 16 MiB
- Allocation alignment: 16 bytes

### Results

| Block Size | Allocations/Round | Arenix (ns) | malloc (ns) |
|---:|---:|---:|---:|
| 16 B | 524,288 | 5.01 | 15.75 |
| 64 B | 131,072 | 11.19 | 12.62 |
| 256 B | 32,768 | 21.01 | 19.66 |
| 1 KB | 8,192 | 53.58 | 52.89 |
| 4 KB | 2,048 | 144.50 | 36.28 |

### Reset Performance

| Block Size | Arenix Reset Time |
|---:|---:|
| 16 B | 0.09 µs |
| 64 B | 0.12 µs |
| 256 B | 0.08 µs |
| 1 KB | 0.06 µs |
| 4 KB | 0.04 µs |

### Memory Statistics

Every workload used one chunk, with 8,388,608 bytes used and 16,777,352 bytes reserved.

### Observations

Arenix performed particularly well for small allocations of 16 and 64 bytes. At 256 bytes and above, its allocation latency approached or exceeded the standard malloc baseline. The largest tested allocation size, 4 KB, showed a substantial performance disadvantage for Arenix.

The results suggest that allocation size influences the performance of the current implementation. Further profiling and repeated measurements are needed to identify the causes.

These are preliminary measurements from one machine and one benchmark configuration. They should not be treated as universal performance claims.


## Benchmark 3: Dynamic Region Growth

### Configuration

- Total allocation volume: 8 MiB
- Allocation size: 64 bytes
- Number of rounds: 10
- Allocations per round: 131,072

### Results

| Metric | 64 KB Initial Capacity | 16 MB Initial Capacity |
|---|---:|---:|
| Average allocation time | 13.70 ns | 23.98 ns |
| Bytes used | 8,388,608 | 8,388,608 |
| Bytes reserved | 16,712,040 | 16,777,352 |
| Chunk count | 8 | 1 |
| Slow paths | 7 | 0 |

### Observations

The 64 KB configuration dynamically expanded to eight chunks while accommodating the 8 MiB workload. The 16 MB configuration completed the workload using one chunk without entering the slow path.

In this particular run, the smaller initial-capacity configuration recorded a lower average allocation time. This is an observation, not evidence that smaller initial capacities are generally faster. Repeated controlled measurements are required to investigate the timing difference.

This benchmark demonstrates the allocator's dynamic growth behavior and provides initial measurements of its allocation overhead.


## Benchmark 4: Checkpoint and Rewind Performance

### Configuration

- Number of checkpoint cycles: 10,000
- Allocations per cycle: 32
- Allocation size: 64 bytes
- Allocation alignment: 16 bytes
- Initial region capacity: 16 MiB

### Results

| Operation | Average Time |
|---|---:|
| Checkpoint creation (`ra_mark`) | 46.75 ns |
| Allocation (`ra_alloc`) | 6.26 ns |
| Rewind (`ra_rewind`) | 51.15 ns |

### Total Timings

| Measurement | Result |
|---|---:|
| All checkpoint operations | 467.48 µs |
| All rewind operations | 511.54 µs |
| Checksum | 4,960,000 |

### Observations

The benchmark demonstrates that Arenix supports repeated checkpoint creation and rewind operations with low measured overhead.

The average combined checkpoint and rewind time was 97.90 ns per cycle. The allocation loop averaged 6.26 ns per allocation.

These are preliminary measurements from one machine. Clock measurement overhead, compiler optimizations and workload characteristics can influence the results. Further controlled testing is required for precise performance conclusions.


## Benchmark 5: Memory Usage and Reset Behaviour

### Configuration

- Total allocation volume: 8 MiB
- Allocation size: 64 bytes
- Number of rounds: 30
- Configuration A: 64 KB initial capacity
- Configuration B: 16 MB initial capacity

### Results

| Metric | 64 KB Initial Capacity | 16 MB Initial Capacity |
|---|---:|---:|
| Average reset time | 4,645.87 ns | 43.2 ns |
| Chunks before reset | 8 | 1 |
| Chunks after reset | 1 | 1 |
| Reserved before reset | 16,712,040 bytes | 16,777,352 bytes |
| Reserved after reset | 65,672 bytes | 16,777,352 bytes |

### Observations

The 64 KB configuration expanded to eight chunks to accommodate the 8 MiB workload. After `ra_reset()`, seven additional chunks were released, leaving the original chunk available for reuse.

The 16 MB configuration required only one chunk. Reset cleared its allocation state without releasing the retained chunk.

The measured reset time was higher for the growing configuration because it had additional chunks to release. These results demonstrate Arenix's ability to reclaim dynamically allocated chunks during reset.

These are preliminary measurements from one machine. Reserved bytes represent allocator-reported reserved memory, not the process's actual resident memory (RSS). Timing results may vary with system conditions and should be validated through repeated controlled experiments.