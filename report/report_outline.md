# Report Outline

## Abstract
- Briefly state the problem: compare Amdahl predicted speedup vs measured multicore speedup on CIMS.
- Summarize benchmark classes (compute, memory, synchronization) and why each matters.
- Summarize key findings: where prediction matches within 10% and where it diverges.

## Introduction
- Explain the motivation for scalability analysis on modern multicore CPUs.
- Define speedup and why ideal linear scaling is uncommon.
- State project objectives and success criteria.

## Literature Survey
- Summarize Amdahl's law and its assumptions.
- Mention practical factors from systems/performance literature that break ideal scaling (memory bandwidth, synchronization, cache effects).
- Connect these factors to your three benchmark classes.

## Proposed Idea
- Explain why these three benchmark classes were chosen:
  - compute-bound: tests arithmetic parallelism limits with a cache-resident seed array and heavy per-thread floating-point recurrence
  - memory-bound: tests bandwidth/cache bottlenecks
  - sync-heavy: tests coordination overhead
- Define the project's reproducible F model:
  - `T1_total`, `T_serial`, `F = clamp((T1_total - T_serial) / T1_total)`
- State the comparison method:
  - measured total speedup (`T1_total / Tp_total`) vs predicted speedup for each thread count
  - note that total runtime includes setup/init, parallel kernel, and explicit serial tail sections
  - use kernel-only runtime only as supporting context, not as the primary Amdahl comparison axis
  - error % and 10% threshold decision rule

## Experimental Setup
- Machine details (CIMS host, compiler version, OpenMP, logical CPUs).
- Build flags and software environment.
- Thread counts used and benchmark parameter grids.
- Repeats, data collection pipeline, and file locations.
- `perf stat` event set and fallback behavior for unsupported events.
- Identify primary perf runs used in analysis (threads `1`, `8`, `32` when available).
- Clarify that quick perf runs are sanity checks and non-quick perf runs are used for final analysis tables.

## Experiments & Analysis
- Present per-benchmark scaling curves/tables (predicted vs measured).
- Use summary tables to report:
  - best scaling point per benchmark
  - Amdahl-within-10% hit rate
  - overall comparison
- Explain discrepancy between predicted and measured speedup using perf counters:
  - memory-bound: higher cache miss pressure / bandwidth saturation
  - sync-heavy: elevated instructions/cycles from synchronization and stalls
  - compute-bound: typically closer to Amdahl when overhead is low
- Explicitly conclude for each benchmark/config whether Amdahl holds within 10%.

## Conclusions
- Summarize what worked well for Amdahl and what did not.
- State the practical lessons about multicore scaling limits.
- Suggest future improvements (NUMA placement, pinning, larger datasets, additional counters).

## References
- Amdahl's original paper/source.
- OpenMP documentation references used.
- Linux perf references.
- Any additional papers or course materials cited.
