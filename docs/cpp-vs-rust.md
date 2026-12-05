# C++ and Rust SimdQuickHeap performance

This report compares this C++ port with the Rust
[`quickheap`](https://github.com/RagnarGrootKoerkamp/quickheap) crate. Both
run the same algorithm. Any gap therefore comes from the compiler, the
standard library, or the build, not from the heap design. For a comparison
between queue algorithms, see the [README](../README.md#performance).

**Verdict.** C++ beats Rust on every measured workload, size and key width:
by 3.7% to 29.5% for `i64` keys and 4.0% to 28.1% for `i32` keys. The
largest gap, on `MostlyPushDecreasing`, comes from a compiler choice in one
binary search. `HeapSort` and `RandomWiggle` show the smallest gaps, about 4%.

## Setup

| Item | C++ | Rust |
| --- | --- | --- |
| Source | `quickheap-cpp` `exp/variants-a1-a5` `92098f1`; heap headers as in `e09543e` | `quickheap-rs` `fork` `4190340`: upstream `64dc581` plus the terminal append, whole-register terminal insert and initialized SIMD reads |
| Heap | `quickheap::detail::SimdQuickHeap<T>`, AVX2 backend, Opts 0 | `quickheap::SimdQuickHeap<T>`, feature `quickheap-avx2`, OPTS 0 |
| Runner | `quickheap_bench` | `quickheap-dev/bench/paired` `quickheap-paired` |
| Compiler | Clang 24.0.0, libstdc++ | rustc 1.101.0-nightly (2026-10-27) |
| Flags | `-O3 -DNDEBUG -mavx2 -mbmi -mpopcnt`, no LTO | `opt-level=3`, `-C target-cpu=native`, `-C force-frame-pointers=yes`, no LTO |
| CPU | Intel Core Ultra 9 285K, P-core 3 | Same |

Collected 2026-12-05 15:59 to 16:17 UTC, `i64` then `i32`, alone on the host
(load average 3.5 to 3.7 from background services). Alternating order
exposes both sides to the same background noise.

**Method.** `benchmark/compare.sh controlled-operations` generated one
fixture per workload, size, and seed: 8 workloads, sizes $2^{10}$ to $2^{16}$
in steps of 4x, seeds 1363692610, 7, and 42. Before timing, both runners
replayed every fixture and produced byte-identical pop traces. A pilot
process per side then timed each fixture 15 times and set its trial count so
that the bootstrap standard error of each side's median falls to 0.5%. Seven
process rounds then timed each fixture on both sides with that plan,
alternating which ran first. Timing covers queue operations only.
[benchmark/CPP-VS-RUST.md](../benchmark/CPP-VS-RUST.md) gives the steps to
reproduce.

## Results

Each cell gives C++ time relative to Rust. Negative means C++ is faster.
Within a round both sides time the same fixture back to back, so their ratio
cancels drift the two share. Each round contributes the mean over seeds of
log(C++ / Rust). The cell gives the Hodges-Lehmann estimate over the 7
rounds. Every 90% interval excludes zero.
`benchmark/evals/cpp_vs_rust_table.py` renders these tables from the raw
`controlled-operations` CSVs.

### `i64` keys

| Workload | $2^{10}$ | $2^{12}$ | $2^{14}$ | $2^{16}$ |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | -4.5% | -3.8% | -4.1% | -3.8% |
| MonotoneConstantSize | -7.5% | -7.7% | -7.8% | -7.8% |
| RandomConstantSize | -6.8% | -6.8% | -8.0% | -8.4% |
| MonotoneWiggle | -6.1% | -4.4% | -4.3% | -4.8% |
| RandomWiggle | -5.8% | -4.2% | -3.7% | -4.3% |
| GeometricMonotoneWiggle | -4.6% | -3.9% | -4.0% | -5.1% |
| WorstCaseDescending | -11.1% | -8.8% | -9.2% | -9.6% |
| MostlyPushDecreasing | -15.7% | -19.2% | -25.1% | -29.5% |

90% intervals:

| Workload | $2^{10}$ | $2^{12}$ | $2^{14}$ | $2^{16}$ |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | -5.0% to -4.0% | -4.4% to -3.3% | -4.3% to -3.9% | -4.1% to -3.2% |
| MonotoneConstantSize | -8.2% to -6.8% | -8.3% to -5.4% | -8.4% to -7.6% | -8.0% to -6.5% |
| RandomConstantSize | -7.5% to -6.1% | -7.1% to -6.4% | -8.7% to -7.3% | -9.2% to -7.6% |
| MonotoneWiggle | -6.4% to -6.0% | -4.7% to -3.2% | -5.0% to -3.9% | -5.2% to -4.4% |
| RandomWiggle | -8.4% to -4.6% | -4.8% to -3.4% | -4.4% to -2.9% | -5.7% to -3.0% |
| GeometricMonotoneWiggle | -7.0% to -4.2% | -4.3% to -3.5% | -4.4% to -3.5% | -7.4% to -4.1% |
| WorstCaseDescending | -14.1% to -9.5% | -9.2% to -8.5% | -9.6% to -8.7% | -11.9% to -9.1% |
| MostlyPushDecreasing | -16.1% to -15.3% | -20.2% to -18.8% | -25.4% to -24.8% | -29.7% to -29.2% |

Absolute times at $n = 2^{16}$, as the median over seeds of nanoseconds per
workload operation. Every workload performs equal numbers of pushes and
pops, so one operation is one push plus one pop, amortized.

| Workload | C++ ns/op | Rust ns/op | 90% interval | Paired rounds |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | 15.79 | 16.42 | -4.1% to -3.2% | 7 |
| MonotoneConstantSize | 16.61 | 18.05 | -8.0% to -6.5% | 7 |
| RandomConstantSize | 7.54 | 8.31 | -9.2% to -7.6% | 7 |
| MonotoneWiggle | 18.08 | 19.00 | -5.2% to -4.4% | 7 |
| RandomWiggle | 15.03 | 15.75 | -5.7% to -3.0% | 7 |
| GeometricMonotoneWiggle | 18.02 | 18.83 | -7.4% to -4.1% | 7 |
| WorstCaseDescending | 15.23 | 16.86 | -11.9% to -9.1% | 7 |
| MostlyPushDecreasing | 13.26 | 18.81 | -29.7% to -29.2% | 7 |

### `i32` keys

| Workload | $2^{10}$ | $2^{12}$ | $2^{14}$ | $2^{16}$ |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | -5.8% | -4.8% | -4.0% | -4.2% |
| MonotoneConstantSize | -9.7% | -9.1% | -9.6% | -9.5% |
| RandomConstantSize | -5.3% | -4.7% | -6.2% | -5.4% |
| MonotoneWiggle | -8.6% | -7.1% | -6.2% | -6.1% |
| RandomWiggle | -7.4% | -4.6% | -4.7% | -4.9% |
| GeometricMonotoneWiggle | -8.0% | -6.6% | -6.2% | -5.6% |
| WorstCaseDescending | -9.4% | -10.0% | -9.8% | -10.5% |
| MostlyPushDecreasing | -18.0% | -21.5% | -23.7% | -28.1% |

90% intervals:

| Workload | $2^{10}$ | $2^{12}$ | $2^{14}$ | $2^{16}$ |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | -6.1% to -5.6% | -5.0% to -4.2% | -4.7% to -2.8% | -4.3% to -3.8% |
| MonotoneConstantSize | -10.1% to -9.4% | -9.5% to -7.2% | -10.1% to -9.1% | -10.0% to -9.0% |
| RandomConstantSize | -6.0% to -4.6% | -5.5% to -4.2% | -6.8% to -5.5% | -6.1% to -4.8% |
| MonotoneWiggle | -9.0% to -8.3% | -7.6% to -6.8% | -6.5% to -6.0% | -6.4% to -5.8% |
| RandomWiggle | -13.8% to -6.4% | -5.8% to -3.7% | -5.9% to -3.8% | -6.2% to -4.4% |
| GeometricMonotoneWiggle | -8.5% to -7.4% | -7.1% to -6.2% | -6.7% to -5.7% | -5.9% to -5.1% |
| WorstCaseDescending | -9.7% to -9.2% | -10.4% to -9.3% | -10.0% to -9.5% | -10.8% to -10.2% |
| MostlyPushDecreasing | -18.8% to -17.3% | -21.7% to -21.3% | -24.1% to -23.7% | -28.4% to -27.8% |

Absolute times at $n = 2^{16}$, as the median over seeds of nanoseconds per
workload operation. Every workload performs equal numbers of pushes and
pops, so one operation is one push plus one pop, amortized.

| Workload | C++ ns/op | Rust ns/op | 90% interval | Paired rounds |
| --- | ---: | ---: | ---: | ---: |
| HeapSort | 14.07 | 14.67 | -4.3% to -3.8% | 7 |
| MonotoneConstantSize | 14.44 | 15.96 | -10.0% to -9.0% | 7 |
| RandomConstantSize | 6.97 | 7.41 | -6.1% to -4.8% | 7 |
| MonotoneWiggle | 16.01 | 17.07 | -6.4% to -5.8% | 7 |
| RandomWiggle | 13.64 | 14.29 | -6.2% to -4.4% | 7 |
| GeometricMonotoneWiggle | 16.02 | 16.97 | -5.9% to -5.1% | 7 |
| WorstCaseDescending | 12.34 | 13.81 | -10.8% to -10.2% | 7 |
| MostlyPushDecreasing | 13.17 | 18.32 | -28.4% to -27.8% | 7 |

## Same algorithm

The headers in [`include/quickheap/detail/`](../include/quickheap/detail)
mirror the Rust crate file by file.

| C++ header | Rust source | Mirrors |
| --- | --- | --- |
| `simd_quickheap.hpp` | `lib.rs` | Bucket layout, `push`, `pop`, `partition`, terminal size 16, key/value heap |
| `simd.hpp` | `simd.rs` | AVX2 compare masks, permutation tables, `push_position` |
| `partitioning.hpp` | `partitioning.rs` | In-place SIMD partition into two buckets |
| `pivots.hpp` | `pivots.rs` | Median of 3 random `(value, position)` samples |
| `rng.hpp` | fastrand 2.5 `Rng` | WyRand; a fresh generator forked from the thread-local one per pivot pick |
| `sort.hpp` | `core::slice` | Small insertion sort and `partition_point` |

The fixture replay check confirms this. Every pop on every fixture returns the
same key in the same order on both sides.

The C++ port differs from Rust in these places; all but the last are
deliberate. None changes which key a pop returns.

| Difference | Reason |
| --- | --- |
| `pop_into(T&)` returns `bool` instead of an optional | GCC returns `std::optional<T>` through a stack spill, which stalled store forwarding on every pop |
| `Vec` growth throws `std::bad_alloc` when `realloc` fails | Leaves the vector intact; Rust aborts instead |
| Key/value `push` reserves both columns before writing | Keeps keys and values paired if an allocation throws; Rust aborts instead |
| `partition` removes the new pivot if partitioning throws | Keeps the heap valid after `std::bad_alloc`; Rust aborts instead |
| The key/value heap orders equal keys by key only | Not ported yet: upstream orders rows by `(key, value)` since `a4b53f5`. Popped keys match; the payload order among equal keys differs, which the C++ API leaves unspecified |

## Why C++ runs faster

This analysis comes from the 2026-10-29 run (`c1b1079` against Rust
`d2b8d55`, `i64`, 15 rounds), before either side gained the terminal append
and whole-register insert. The `MostlyPushDecreasing` and monotone gaps are
about the same size in the run above. The `RandomWiggle` gap grew from about
2% to 4% to 7%; it was not profiled again.

**`MostlyPushDecreasing`, 16% to 28%.** Most pushes in this workload are
decreasing keys, so the heap accumulates more than 64 pivots. `push` then
locates the bucket with `partition_point`, a binary search over the pivots.
Rust's `partition_point` selects with `hint::select_unpredictable`, so rustc
emits a conditional move (`cmovl`). The C++ port writes the same select as a ternary, which Clang compiles to a
conditional branch (`jl`).
The branch predicts well here because consecutive keys land in nearby
buckets. The processor then speculates past each comparison, while the
conditional move waits for every load. Counters on one $2^{16}$ fixture,
whole process, 50 trials:

| Counter | C++ | Rust |
| --- | ---: | ---: |
| Cycles | 3.56 G | 4.84 G |
| Instructions | 13.42 G | 13.74 G |
| Branch misses | 20.6 M | 19.7 M |

Instruction and branch-miss counts nearly match. Rust needs 36% more cycles
for the same work. Deeper searches at larger `n` widen the gap, which matches
the trend across columns. An earlier GCC build of the same C++ ran this
workload 1% to 2% slower than Rust, so this gap depends on the compiler, not
on the C++ source.

**Monotone workloads, 6% to 11%.** A `perf record` profile of
`MonotoneConstantSize` at $2^{16}$, one run per side at 900 Hz, splits the
samples as follows:

| Function | C++ samples | Rust samples |
| --- | ---: | ---: |
| `pop` | 234 | 271 |
| `partition` | 200 | 210 |
| `push` | 162 | 149 |
| Pivot sampling (`random_range`, RNG, median select) | 34 | 60 |

Pivot sampling costs Rust 26 more samples. Each Rust `random_range` call looks
up the thread-local generator and clones its `Rc` handle. Rust also calls
`select_nth_unstable` out of line to take the median, where C++ inlines the
insertion sort. Rust's `pop` costs 37 more samples. This profile does not
isolate why. The C++ `push` costs 13 more samples. The net difference of
about 60 samples, roughly 9% of the profile, matches the measured 10%.

**Random-key workloads, 2% to 8%.** `RandomConstantSize` and `RandomWiggle`
spend their time on unpredictable partitions in both languages. C++ leads
`RandomWiggle` by about 2% at every size. Its lead on `RandomConstantSize`
falls from 7.5% at $2^{10}$ to 2.2% at $2^{16}$. Cycle counts on one
`RandomWiggle` fixture matched within 0.2% in an earlier whole-process
measurement, so this report does not isolate the cause.

## Build differences

The comparison builds each side the way its own project builds benchmarks.
These differences remain:

- Rust compiles with `-C target-cpu=native`. C++ enables only AVX2, BMI, and
  POPCNT. The heap uses no instruction beyond these on either side.
- Rust keeps frame pointers. This adds a few instructions to every non-inlined
  call.
- C++ uses Clang 24 here. GCC changes the `MostlyPushDecreasing` result, as
  noted above.

## Earlier optimizations

Before the alignment, the C++ heap used Highway and algorithm changes that
upstream Rust lacks. [`optimizations.md`](optimizations.md) lists those
changes, their measured effects, and which ones apply to the current code.
