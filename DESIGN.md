# Arenix — Design and Architecture

## 1. Overview

Arenix is a region-based memory allocator implemented in C++17.

Instead of allocating and freeing every object individually, Arenix provides a memory region from which multiple allocations can be served efficiently.

The allocator uses a bump-pointer strategy, dynamically growing memory chunks, checkpoints, and region resets.

## 2. Design Goals

The main design goals are:

- Provide fast memory allocation.
- Reduce repeated calls to the system memory allocator.
- Support dynamic memory growth.
- Maintain correct memory alignment.
- Support checkpoints and rewind operations.
- Provide allocation statistics.
- Ensure reliable behaviour under different workloads.

## 3. Architecture

The implementation consists of two main components:

- Public API: `include/region_alloc.h`
- Allocator implementation: `src/region_alloc.cpp`

The implementation maintains region metadata and a linked sequence of memory chunks.

### 3.1 Region Structure

A region maintains information such as:

- First memory chunk.
- Current memory chunk.
- Initial chunk capacity.
- Maximum allowed capacity.
- Allocation statistics.
- Marker validation information.

### 3.2 Memory Chunks

A memory chunk contains:

- A pointer to its allocated memory.
- Its total capacity.
- The amount of memory currently used.
- A pointer to the next chunk.

Chunks allow the allocator to grow when the current chunk does not have enough available space.

## 4. Bump-Pointer Allocation

Arenix uses bump-pointer allocation.

The allocator maintains an offset indicating the next available position in the current chunk.

For each allocation:

1. Calculate the required alignment.
2. Find the next aligned memory position.
3. Check whether the requested memory fits.
4. Return the memory address.
5. Advance the allocation offset.

This approach avoids searching through individual free blocks during normal allocation.

## 5. Dynamic Memory Growth

When the current chunk cannot satisfy an allocation, Arenix creates another chunk.

The growth strategy considers:

- Initial chunk capacity.
- Requested allocation size.
- Alignment requirements.
- Existing chunk capacity.
- Maximum region capacity.

The new chunk becomes the current allocation chunk.

This allows large allocations to succeed without requiring all memory to exist in one contiguous chunk.

## 6. Memory Alignment

Memory alignment ensures that allocated addresses satisfy the requested alignment.

Arenix supports alignment requirements up to `RA_MAX_ALIGN`, defined by the public API.

Invalid alignment values are rejected.

An alignment value of zero is treated as alignment one.

## 7. Checkpoints and Rewind

Arenix supports checkpoints through the marker API.

A checkpoint stores information about the allocation state at a particular point.

The rewind operation restores the region to that earlier state.

This includes restoring relevant allocation statistics and releasing memory chunks created after the checkpoint when appropriate.

Nested checkpoints are supported.

## 8. Region Reset

The reset operation reclaims allocated memory within a region.

Instead of destroying the entire region, Arenix retains its initial chunk for reuse.

Reset also invalidates previously created checkpoints.

This makes reset useful for workloads where temporary allocations are repeatedly created and discarded.

## 9. Allocation Statistics

Arenix provides statistics through `ra_get_stats`.

The tracked values include:

| Statistic | Meaning |
|---|---|
| `bytes_requested` | Total live requested allocation bytes |
| `bytes_used` | Memory consumed, including allocation overhead |
| `bytes_reserved` | Memory reserved by the region |
| `peak_bytes_used` | Highest recorded memory usage |
| `slow_path_count` | Number of allocations requiring the slow path |
| `chunk_count` | Number of memory chunks |

These statistics help understand allocator behaviour and memory consumption.

## 10. Extended Allocation

Arenix also provides `ra_alloc_ex`.

This API accepts an extended allocation request containing:

- Requested size.
- Alignment.
- Allocation hint.
- Group identifier.

Optional placement-related capabilities are not currently advertised by the implementation.

## 11. Error Handling

The allocator handles invalid inputs and allocation failures without terminating the application.

Examples include:

- Invalid alignment.
- Invalid configuration.
- Impossible allocation sizes.
- Capacity limit exceeded.
- Memory allocation failure.

Failed allocations return `NULL`.

## 12. Concurrency

The implementation supports multiple independent regions.

The conformance suite validates the use of separate regions across multiple threads.

This does not imply that simultaneous operations on the same region are thread-safe.

## 13. Testing and Validation

Arenix was tested using the official conformance suite.

The validation includes:

- Identity and lifecycle.
- Alignment and invalid arguments.
- Zero-size allocation.
- Allocation integrity and overlap.
- Large allocation and dynamic growth.
- Maximum capacity.
- Basic and nested checkpoints.
- Reset and statistics.
- Extended allocation.
- Multiple regions.
- Multithreaded independent-region usage.
- Fuzz testing.
- Memory hygiene.
- Leak checks.

### Validation Result

The implementation passed both official builds:

- Release build.
- AddressSanitizer and UndefinedBehaviorSanitizer build.

Final result:

`RESULT: CONFORMANT (both builds passed)`

## 14. Current Capability Scope

The implementation currently reports `caps=0x00`.

Optional capabilities such as individual-block free, epochs, and prefaulting are not advertised.

The implementation focuses on the required region allocation, growth, checkpoint, rewind, reset, and statistics behaviour.

## 15. Future Improvements

Potential future improvements include:

- Individual allocation reuse.
- Epoch-based allocation management.
- Prefaulting support.
- Allocation hints and group-based placement.
- More extensive performance benchmarking.
- Comparison with standard memory allocation.

These are potential extensions, not claims about currently implemented functionality.

---

**Project:** Arenix — A Cache-Aware Region Allocator  
**Language:** C++17  
**Domain:** Systems Programming, Operating Systems, Computer Architecture