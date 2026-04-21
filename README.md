# Multicore Scalability Project (OpenMP on Linux)

## Goal
This project analyzes how real multicore speedup compares with Amdahl's law predictions on a CIMS Linux machine using OpenMP.

The workflow includes:
1. Three benchmark classes (compute-bound, memory-bound, synchronization-heavy)
2. Predicted speedup from Amdahl's law
3. Measured speedup from 1 to p threads on real hardware
4. Hardware counters (`perf stat`) to explain discrepancies
5. Automatic determination of when Amdahl prediction is within 10% of measured speedup

## Benchmark Programs
All executables are in `bin/` after build.

### 1) `compute_bound`
- High arithmetic intensity with a small cache-resident seed array
- Per-thread private multi-accumulator arithmetic kernel (many FMA-style updates per seed)
- Padded per-thread output slots to avoid false sharing during final checksum collection
- Lower memory traffic relative to floating-point work, making it a clearer compute-bound example

### 2) `memory_bound`
- Streaming array kernel (triad-style updates over large arrays)
- Arrays are aligned with `posix_memalign`
- Problem sizes include configurations that exceed cache

### 3) `sync_heavy`
- `--mode atomic`: frequent `#pragma omp atomic` updates on shared state
- `--mode barrier`: tiny work chunks separated by frequent `#pragma omp barrier`
- `--sync-frequency` controls synchronization intensity

## Common CLI
All benchmarks support:
- `--size`
- `--iters`
- `--threads`
- `--repeats`
- `--output <path>` (optional append-to-CSV)

`sync_heavy` additionally supports:
- `--mode atomic|barrier`
- `--sync-frequency`

Each run prints machine-readable CSV to stdout with at least:
- `benchmark,mode,size,iters,repeats,threads,runtime_sec,checksum`

The implementation also includes:
- `sync_frequency`
- `total_runtime_sec`
- `serial_overhead_sec`

## Amdahl Model and F Definition
Amdahl prediction function (implemented in `src/amdahl.c`):

`predicted_speedup(F, p) = 1 / ((1 - F) + F / p)`

Reproducible F definition for each benchmark configuration:
1. Measure one-thread total runtime `T1_total`
2. Measure one-thread serial overhead `T_serial` (setup + explicit non-parallel sections)
3. Compute:

`F = clamp((T1_total - T_serial) / T1_total, 0, 1)`

Then for each thread count `p`:
- measured total speedup = `T1_total / Tp_total`
- predicted speedup = Amdahl formula using F
- error % = `abs(predicted - measured_total) / measured_total * 100`
- Amdahl holds within 10% if error <= 10

Important workflow consistency note:
- `T_total` includes the same benchmark workflow used in real execution: setup/init, parallel kernel, and explicit serial tail/book-keeping.
- `T_serial` is measured from setup/init and explicit non-parallel sections in that same workflow.
- Because of that, Amdahl prediction and measured speedup are compared on the same timing basis (`total_runtime_sec`).
- `runtime_sec` (kernel-only average) is still recorded in raw CSV for additional context, but it is not the primary speedup used for Amdahl comparison.

## Build and Run
Build:
```bash
./scripts/build.sh
```

Smoke test:
```bash
./scripts/smoke_test.sh
```

Full experiments:
```bash
./scripts/run_experiments.sh
```

Quick experiments:
```bash
./scripts/run_experiments.sh --quick
```

Perf counters:
```bash
./scripts/run_perf.sh
```

Quick perf:
```bash
./scripts/run_perf.sh --quick
```

## Output Files
- `results/raw/*.csv`: raw benchmark rows from each executable
- `results/perf/perf_stat.csv`: hardware counter results
- `results/summary/speedup_detailed.csv`: predicted speedup vs measured total speedup table
- `results/summary/best_scaling.csv`
- `results/summary/amdahl_holds.csv`
- `results/summary/overall_comparison.csv`
- text and markdown table variants in `results/summary/`

## Reproducible Workflow
1. Build and smoke test
2. Run experiment sweep over thread counts (`1 2 4 8 16 32 64`, capped by `nproc`)
3. Summarize into speedup/error/hold tables
4. Run perf collection on representative configurations, with primary thread counts `1`, `8`, and `32` when available
   - `run_perf.sh --quick` uses smaller problem sizes/repeats for fast validation
   - `run_perf.sh` (without `--quick`) is the primary dataset for report analysis
5. Use summary + perf data in report analysis

## Limitations
- Benchmarks are synthetic microbenchmarks by design; they isolate scaling patterns but are not full applications.
- `perf` event availability depends on host permissions/configuration. The script degrades gracefully and records unsupported events.
- Turbo/frequency effects and OS noise can affect exact run-to-run numbers.
