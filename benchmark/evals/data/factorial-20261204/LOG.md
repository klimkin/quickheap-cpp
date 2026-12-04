# Factorial redo, 2026-12-04

Goal: rerun the A1..A9 factorial (screening, follow-up, confirmation) in C++
and Rust after (a) the straight-line/AVX2 A5 network in both languages and
(b) rebasing the Rust fork onto upstream/master fdc90e8. Then regenerate both
README plots with the best combinations as extra lines.

## Setup

- C++: quickheap-cpp-variants exp/variants-a1-a5 @ 9dee272 (bench binary
  from conan package 2f56d66, same code as d689d9b), frozen as cpp_bench.
- Rust: quickheap-rs fork @ 051f396 (rebased), bench built
  --no-default-features --features avx2, frozen as rust_bench.
- Host: Intel Core Ultra 9 285K. C++ pinned to CPU 3, Rust to CPU 5 (both
  P-cores), run at the same time as in the 2026-11 run. Comparisons stay
  within one language; runs are shuffled per pass.
- Protocol and designs: benchmark/evals/factorial.py (C++ repo).

## Decisions
screening opts: 0,944,872,216,740,340,396,572,482,594,650,314,774,182,110,990,961,113,169,793,293,661,589,509,547,403,331,763,199,887,943,31

### Screening (2026-12-04 01:15-03:33 UTC, 5 passes each)

- One host stall: Rust pass 2, OPTS 340 i32 MonotoneConstantSize n=1024 had
  repeats 1.37/119/34 ns per op/lg n; the 32 ns cutoff then skipped n >= 4096
  for that cell. factorial.py drops cells missing a design, so only the
  n=1024 cell carries the outlier median. Kept as measured.
- Main effects overall, C++ / Rust: A1 -9.2/-8.3, A2 -1.1/-0.5, A3 -0.3/-0.2
  (ns), A4 +0.2 (ns)/-1.0, A5 -8.0/-8.1, A6 -0.6/-0.6, A7 -15.5/-11.0,
  A8 +40/+16, A9 +7.4/+2.6, dummy -0.2/-0.1.
- Decision: follow-up on A1 A2 A4 A5 A6 A7, the same six as 2026-11. Drop A3
  (neutral), A8 and A9 (harmful). A4 stays for the A1xA4 chain (-1.3/-0.6)
  and Rust's main effect. Chain A4xA6/A5xA7 is +4.4/+5.3, likely A5xA7
  (A7's 32-key terminal layers bypass the 16-key network); the half fraction
  separates two-factor interactions.
- follow-up opts: 0,192,144,80,136,72,24,216,130,66,18,210,10,202,154,90,129,65,17,209,9,201,153,89,3,195,147,83,139,75,27,219
03:59:07 upstream A/B: built pre-rebase bench on CPUs 16-23; A/B on CPU 7 follows, concurrent with follow-up
04:01:50 upstream A/B done
Result: rebased Opts 0 vs pre-rebase, geomean over 2 types x 3 sizes, 7 passes on CPU 7: Monotone -1.9, WorstDesc -3.0, PushDecr -4.0, HeapSort -1.5 (all four -2.6); RandomConstantSize +7.7 but its key range changed upstream (2^15 -> T::stride()).
04:08:48 Stopped the C++ follow-up (old baseline) to rerun C++ on 68e20c4 (upstream fdc90e8 alignment); partial data kept in follow-cpp/ as pre-alignment.

## C++ realigned with upstream fdc90e8 (68e20c4)

- 04:13:30: cpp_bench_v2 = quickheap-cpp-variants 68e20c4 (package ae8c760,
  bench built on CPU 3 + E-cores). C++ phases rerun on it: screen2-cpp, then
  follow2-cpp and confirm2-cpp. The first C++ screening (screen-cpp) stays as
  the pre-alignment record; follow-cpp is partial (stopped in pass 2).

### Rust follow-up (03:34-05:34 UTC, 5 passes)

- Host stall again in pass 1: OPTS 66 i32 MonotoneConstantSize n=1024
  (36.7/1.5/51.7 ns); n >= 4096 skipped for that cell. Kept as measured.
  Load reached 12-17 at the start of passes 2-3 during C++ builds on E-cores.
- Main effects: A1 -11.0, A2 -0.0, A4 -1.2, A5 -8.3, A6 -0.6, A7 -11.5;
  A5xA7 +6.1 (confirmed), A1xA4 -0.4, A2xA4 -0.4, A2xA7 +0.5.
- Predicted best: 217 (A1+A4+A5+A6+A7) -29.1, 219 -29.0, 155 -28.1,
  209 -28.0, 153 -27.9, 201 -27.1.
- Decision: confirmation set for both languages: 0,201,203,207,209,153,217,219,221
  (base, shared four, +A2, +A3 checks, drop-one checks around 217).

### Rust confirmation (05:35-06:17 UTC, 7 passes, CPU 5)

- 217 -29.36 [-29.88,-28.84] (predicted -29.07); 221 -29.38; 219 -29.03;
  153 -28.51; 209 -28.26; 203 -27.01; 207 -27.00; 201 -26.35.
- Rust best stays 217 (A1+A4+A5+A6+A7). A2 and A3 add nothing on top.
- Load at pass starts reached 11-14 in passes 3, 5, 6, 7 (other sessions plus
  my analysis runs); passes are shuffled, so it spreads across designs.

### C++ screening on 68e20c4 (04:13-06:36 UTC, 5 passes, CPU 3)

- Main effects: A1 -5.7, A2 -1.2, A3 -0.3 (ns), A4 +0.1 (ns), A5 -7.6,
  A6 -1.1, A7 -14.4, A8 +38.6, A9 +7.6, dummy -0.3; A1xA4 chain -1.2,
  A4xA6/A5xA7 chain +4.4. A1 shrank from -9.2 (PushDecr -18.8 -> -9.6),
  consistent with the cheaper SIMD terminal insert in the baseline.
- Decision: follow-up on A1 A2 A4 A5 A6 A7, as for Rust.
- Decision: split C++ follow-up passes over CPU 3 (passes 1-3) and CPU 5
  (passes 4-5) with run_cpp_passes.sh to halve the phase. Comparisons stay
  within a pass on one core; core differences only widen pass intervals.

### Noise check (07:05 UTC, on request)

- Within-cell repeat spread per pass: median 2.2-3.0%, p90 8-10% in every
  pass of every phase, independent of the load at pass start (3-17).
- Per-design shift from its cross-pass median: worst 2.3%; confirm-rust
  passes 5-7 slightly wider (1.1-1.7 pp p90-p10) than the rest (0.1-1.1 pp).
- Robustness: confirm-rust from quiet passes 1,2,4 only moves each result
  <= 0.3 pp, ranking unchanged; screen2-cpp without pass 5 moves each main
  effect <= 0.1 pp. Decision: no rerun.

### C++ follow-up on 68e20c4 (06:36-07:37 UTC, passes 1-3 CPU 3, 4-5 CPU 5)

- Main effects: A1 -7.0, A2 -2.4, A4 +0.2 (ns), A5 -8.4, A6 -1.1, A7 -9.5;
  A5xA7 +4.5, A1xA4 -0.7, A2xA7 +0.7, A1xA2 -0.4.
- CPU 3 passes vs CPU 5 passes: every main effect within 0.2 pp.
- Predicted best: 219 (A1+A2+A4+A5+A6+A7) -25.4, 211 -25.1, 155 -24.6,
  147 -24.1, 217 -23.6.
- Decision: confirm the same nine Opts as Rust; 211 is not in the C++
  catalog and adding it would replace the frozen binary mid-run.
  Passes 1-4 on CPU 3, 5-7 on CPU 5.

### C++ confirmation on 68e20c4 (07:37-08:01 UTC, passes 1-4 CPU 3, 5-7 CPU 5)

- 219 -25.59 [-25.82,-25.37] (predicted -25.44); 221 -23.40; 217 -23.39;
  209 -23.21; 153 -22.35; 207 -21.82; 203 -21.54; 201 -20.14.
- C++ best: 219 (A1+A2+A4+A5+A6+A7). CPU 3 and CPU 5 halves agree within 0.6 pp.
- README plots draw 201, 217 and 219 in both languages.
08:01:38 Rust README plot sweep started (fork 051f396 + 219 line, plot.sh, CPU 3)
