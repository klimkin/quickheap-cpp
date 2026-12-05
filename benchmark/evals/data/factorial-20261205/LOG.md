# Factorial rerun after terminal-insert design B and the soundness fixes

- C++: quickheap-cpp-variants exp/variants-a1-a5 @ 5aec4a9 (package 3171d467);
  cpp_bench (factorial), cpp_bench_full (README, external+boost).
- Rust: quickheap-rs fork @ fcb4ef2 (rebased onto upstream 64dc581, sentinel
  fix dropped in favour of upstream's); rust_bench --no-default-features --features avx2.
- Same protocol as factorial-20261204: screening 2^(10-5), follow-up 2^(6-1),
  confirmation of nine Opts, 5/5/7 passes; C++ on CPU 3, Rust on CPU 5.
23:03:34 screening started

## Side work during screening (CPU 7 A/Bs and E-core builds)

- Upstream PR branches pushed to klimkin/quickheap from upstream 64dc581:
  fix/terminal-append 02b4278, perf/terminal-simd-insert f08539a (stacked),
  fix/simd-uninit-reads 18fc1ae, fix/bench-elemt-bound 7e7d8be.
  A/Bs ran on CPU 7 concurrently with the screening (short, interleaved).

## Screening result (done 01:13 UTC)

- Same shape as 2026-12-04: A1, A5, A7 large wins; A8, A9 slower; A2, A6
  small wins; A3 ~0; A4 mixed in C++, -2.6% in Rust. Dummy -0.2..-0.4%.
- Host load 6-9 during screening (E-core review builds); P-cores 3/5 pinned.
- Analysis uses factorial.py 77bfa57 (cells balanced across passes).
- Decision: follow-up on A1 A2 A4 A5 A6 A7, as before; same frozen binaries.
01:13:48 follow-up started

## Follow-up result (C++ done 02:44, Rust 03:01 UTC)

- C++: A1 -12.5, A2 -2.8, A4 +0.1, A5 -8.9, A6 -1.3, A7 -13.3 (all scope).
- Rust: A1 -13.4, A2 -0.5, A4 -3.0, A5 -8.7, A6 -0.5, A7 -16.4.
- Predicted best: 219 in both (C++ -33.7%, Rust -36.5%); next C++ 211, 155;
  Rust 217, 155. Frozen binaries lack 211 and 155, so keep the earlier
  confirmation set for comparability: 0,201,203,207,209,153,217,219,221.
03:01:36 confirmation started

## Confirmation result (C++ done 03:38, Rust 03:39 UTC, 7 passes)

- C++ vs Opts 0: 219 -34.1% [-34.9, -33.2]; next 221 -32.4, 217 -32.1.
  Paired against 219: 221 +2.6% [+2.2, +3.1], 217 +3.1% [+2.8, +3.4].
  Best C++: 219 (was 219 at -25.6% before design B).
- Rust vs Opts 0: 221 -36.5%, 217 -36.1%, 219 -35.9%. Paired against 217:
  221 -0.6% [-1.6, +0.4], 219 +0.4% [-0.5, +1.3]: tied. 153 +1.4% and
  below are slower. Best Rust: 217 / 219 / 221 tied (217 was -29.4%).
