Quick start (CIMS Linux, gcc + OpenMP)

1) Build
   ./scripts/build.sh

2) Smoke test
   ./scripts/smoke_test.sh

3) Run full experiment sweep
   ./scripts/run_experiments.sh
   (for a faster check: ./scripts/run_experiments.sh --quick)

4) Collect perf counters
   ./scripts/run_perf.sh
   (for a faster check: ./scripts/run_perf.sh --quick)
   Primary perf analysis runs use threads 1, 8, and 32 when available.
   Use non-quick mode for report-quality perf data; quick mode uses smaller settings.

Outputs:
- Raw benchmark CSVs: results/raw/
- Perf counter CSVs: results/perf/
- Summary CSV/TXT/MD tables: results/summary/

Speedup basis used in summaries:
- Amdahl comparison uses total runtime basis:
  measured_total_speedup = T1_total / Tp_total
- runtime_sec (kernel-only) is still kept in raw CSV for context.
