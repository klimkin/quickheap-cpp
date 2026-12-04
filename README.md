# Quickheap C++

Pure C++ port of [quickheap](https://github.com/RagnarGrootKoerkamp/quickheap).
Descending pivots divide reusable buckets. Pop partitions oversized minimum
buckets, then sorts at most 16 entries. The algorithm mirrors upstream Rust
`SimdQuickHeap` step for step. x86-64 builds use AVX2 intrinsics and require an
AVX2 CPU. `-o quickheap/*:scalar=True` builds portable scalar kernels.

## Build and test

Requires Conan 2, CMake 4, Ninja, and a C++20 compiler. Public C++ headers
support C++17 consumers. Conan profiles select build standard. Conan supplies
Catch2 3.16 or newer for library tests.

If no Conan profile is configured, detect the installed compiler first.

```sh
conan profile detect
```

Build with the detected profile.

```sh
conan build . --build=missing
conan create . --build=missing
```

## Use C++

```cpp
#include <quickheap.hpp>

quickheap::Heap<std::uint64_t> queue;
queue.push(7);
queue.push(1);
auto minimum = queue.try_pop();  // 1

quickheap::KvSimdQuickHeap<std::int64_t> events;
events.push(-4, 42);
auto event = events.try_pop();   // pair(-4, 42)
```

Both heaps support `int32_t`, `uint32_t`, `int64_t`, and `uint64_t`.
Duplicate keys are valid. Equal-key payload order is unspecified. Heaps are
move-only. After moving, destroy or assign the source before using it.
`pop()` requires a nonempty heap. `try_pop()` returns `std::nullopt` when empty.

## Use C

```c
#include <quickheap.h>

QuickHeapU64 *queue = quickheap_u64_new();
quickheap_u64_push(queue, 7);
uint64_t value;
bool found = quickheap_u64_pop(queue, &value);
quickheap_u64_free(queue);
```

Existing `quickheap_<type>_*` declarations match the Rust headers. Empty pop
returns false and leaves output untouched. Null arguments and allocation
failures abort. Capacity counts allocated element slots across buckets,
including retained empty buckets. Key/value capacity sums both columns.

## Link with CMake

```cmake
find_package(quickheap REQUIRED CONFIG)
target_link_libraries(app PRIVATE quickheap::quickheap)
```

Conan's CMakeDeps generator provides `quickheap::quickheap` and propagates
dependencies for static and shared packages. Consumers require only Quickheap.
Public headers do not expose SIMD types. Installed headers and libraries support
Conan editable packages.

`quickheap/detail/` holds the header-only heap that the library wraps. The
benchmarks include it directly so heap calls inline, as the Rust harness does.
These headers require C++20, select AVX2 kernels only when compiled with AVX2
enabled, and are not a stable API.

## Performance

![Runtime per element divided by lg n for i32 and i64 keys](docs/img/algorithms.svg)

Each heap holds `n` keys and repeats `10n` times: pop the minimum, then push
it back plus a random offset (`MonotoneConstantSize`). The plot shows `i32`
and `i64` keys and divides time per pair by $\log_2 n$, so a comparison heap
with constant per-level cost draws a flat line. Each point is the median of
three separate passes over all sizes. The figure follows the layout of the
upstream Rust README. The coloured solid lines are `Opts` variants of the same
heap from the factorial analysis in
[docs/variants-factorial.html](docs/variants-factorial.html): 201 is the flag
set both languages share, 217 is Rust's best, and 219 is C++'s best.

The table gives nanoseconds per push and pop pair for `u64` keys, the median
of 3 trials. LLC misses counts `PERF_COUNT_HW_CACHE_MISSES` per pair at
$2^{25}$. A `*` marks a single trial: each of those runs takes 10 to 20
minutes. The top half lists the plotted heaps; the bottom half lists other
implementations.

| Heap | Algorithm | $2^{10}$ | $2^{15}$ | $2^{20}$ | $2^{25}$ | LLC misses |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `std_priority_queue` | `std::priority_queue` binary heap | 34.5 | 53.3 | 82.7 | 182.0 | 23.127 |
| `dary8` | 8-ary heap, hole sift | 14.8 | 17.4 | 39.9 | 263.7 | 5.418 |
| `weak_heap` | Weak heap | 18.4 | 28.0 | 71.0 | 450.8 | 13.322 |
| `radix_heap` | Radix heap, native | 24.7 | 29.1 | 33.8 | 40.5 | 1.403 |
| `sequence_heap` | Sanders' sequence heap | 28.3 | 46.5 | 64.7 | 82.8 | 1.217 |
| `s3q` | S3Q sample-sort queue | 18.4 | 19.0 | 23.9 | 33.7 | 1.534 |
| `original_quickheap` | Original quickheap, Paredes & Navarro | 40.6 | 49.3 | 61.5 | 75.0 | 1.376 |
| `scalar_quickheap` | Scalar quickheap | 35.1 | 49.2 | 63.3 | 80.6 | 2.177 |
| `quickheap` | SimdQuickHeap, AVX2 | 15.6 | 16.8 | 20.2 | 25.2 | 1.402 |
| | | | | | | |
| `custom_binary_heap` | Binary heap, swap sift | 18.5 | 28.0 | 85.9 | 641.9 | 11.376 |
| `dary4` | 4-ary heap, hole sift | 10.4 | 20.7 | 40.2 | 297.5 | 6.453 |
| `dary16` | 16-ary heap, hole sift | 18.3 | 26.0 | 44.0 | 237.2 | 6.325 |
| `custom_dary4` | 4-ary heap, swap sift | 12.9 | 23.3 | 62.5 | 353.9 | 10.039 |
| `custom_dary8` | 8-ary heap, swap sift | 17.6 | 28.5 | 57.8 | 280.9 | 9.297 |
| `boost_dary4` | Boost 4-ary heap | 15.6 | 27.4 | 55.6 | 355.6 | 11.017 |
| `external_radix_heap` | Radix heap, `iwiwi/radix-heap` | 24.0 | 28.7 | 32.7 | 37.4 | 1.012 |
| `blocked_quickheap` | Quickheap, linked 128-slot blocks | 64.1 | 86.2 | 107.1 | 151.7 | 5.823 |
| `boost_fibonacci` | Boost Fibonacci heap | 67.6 | 123.5 | 519.0 | 1526.8\* | 42.410\* |
| `boost_pairing` | Boost pairing heap | 125.8 | 233.2 | 895.9 | 2832.9\* | 64.745\* |
| `boost_binomial` | Boost binomial heap | 251.8 | 388.9 | 904.6 | 2032.3\* | 42.669\* |
| `boost_skew` | Boost skew heap | 55.6 | 126.5 | 554.8 | 2503.7\* | 48.423\* |

Notes on the table:

- Radix heaps require monotone keys. This workload satisfies that; general
  workloads do not.
- The Rust README reports an "L2 misses" column measured on AMD. Its counter
  differs, so the miss columns are not comparable.

Data types at $n = 2^{20}$, median of 5 trials:

| Data type | Heap | ns/pair |
| --- | --- | ---: |
| `u32` | `quickheap` | 16.1 |
| `u64` | `quickheap` | 20.5 |
| `(u32,u32)` | `kv_quickheap` | 27.7 |
| `(u64,u64)` | `kv_quickheap` | 35.5 |

Measured 2026-12-04 on an Intel Core Ultra 9 285K, pinned to P-core 3, with
Clang 24 `-O3 -mavx2 -mbmi -mpopcnt`. Only background services ran on the host.
[benchmark/ALGORITHMS.md](benchmark/ALGORITHMS.md) reproduces the plot and
tables. [docs/cpp-vs-rust.md](docs/cpp-vs-rust.md) compares this port with
the Rust crate on the same algorithm.

## Run benchmarks

Local performance checks use Catch2 benchmarks in `test/`. A normal test
build creates `quickheap_benchmark`. Run benchmarks explicitly.

```sh
build/Release/test/quickheap_benchmark '[!benchmark]'
build/Release/test/quickheap_benchmark '[!benchmark]' --section 1024 \
    --benchmark-samples 1 --benchmark-warmup-time 0 --benchmark-no-analysis
```

Eight workloads cover signed and unsigned 32-bit and 64-bit keys with
key-only and key/value Quickheap. Catch2 controls calibration, warmup, and
samples. Input generation, setup, output validation, and destruction stay
outside timing. Each calibrated iteration uses fresh queue and output state.
Benchmark tests use hidden `[!benchmark]` tags and run separately from CTest
correctness checks. `BUILD_TESTING=OFF` excludes local test targets.

Algorithm and configuration comparisons use the separate Conan application
under `benchmark/`. Build Quickheap with `conan create .`, then follow
[comparison build and run instructions](benchmark/README.md). The main
package builds and tests without the `benchmark/` directory.

## Verify the port

Conan build and package creation run correctness checks by default. Tests cover
all integer types, both heap variants, C callers, and external C/C++ consumers.
Differential checks compare deterministic traces with Rust and Python's
min-heap oracle.

```sh
python3 scripts/differential.py build/Release/test/quickheap_trace
```

Rust is needed only for this comparison. See
[verification instructions](docs/verification.md) for package configurations
and platform coverage.
