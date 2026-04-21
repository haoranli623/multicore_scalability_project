#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

QUICK=0
if [[ "${1:-}" == "--quick" ]]; then
  QUICK=1
fi

mkdir -p results/raw results/summary
rm -f results/raw/compute_bound.csv results/raw/memory_bound.csv results/raw/sync_heavy.csv

scripts/build.sh

NCPU=$(nproc)
BASE_THREADS=(1 2 4 8 16 32 64)
THREADS=()
for t in "${BASE_THREADS[@]}"; do
  if (( t <= NCPU )); then
    THREADS+=("$t")
  fi
done

if (( ${#THREADS[@]} == 0 )); then
  echo "No usable thread counts found." >&2
  exit 1
fi

echo "Detected nproc=$NCPU, using threads: ${THREADS[*]}"

if (( QUICK == 1 )); then
  # Tuned for clearer compute-bound behavior while keeping quick mode practical.
  COMPUTE_CONFIGS=("16384 900" "32768 1200")
  MEMORY_CONFIGS=("1000000 8" "4000000 8")
  SYNC_CONFIGS=("atomic 8000 6 2" "barrier 8000 6 20" "atomic 8000 6 80")
  REPEATS=2
else
  COMPUTE_CONFIGS=("8192 1200" "32768 1600" "65536 2200")
  MEMORY_CONFIGS=("2000000 24" "8000000 16" "24000000 10")
  SYNC_CONFIGS=("atomic 60000 30 2" "atomic 60000 30 8" "barrier 60000 30 4" "barrier 60000 30 32" "atomic 60000 30 64")
  REPEATS=3
fi

for cfg in "${COMPUTE_CONFIGS[@]}"; do
  read -r size iters <<< "$cfg"
  for threads in "${THREADS[@]}"; do
    ./bin/compute_bound \
      --size "$size" --iters "$iters" --threads "$threads" --repeats "$REPEATS" \
      --output results/raw/compute_bound.csv > /dev/null
  done
done

for cfg in "${MEMORY_CONFIGS[@]}"; do
  read -r size iters <<< "$cfg"
  for threads in "${THREADS[@]}"; do
    ./bin/memory_bound \
      --size "$size" --iters "$iters" --threads "$threads" --repeats "$REPEATS" \
      --output results/raw/memory_bound.csv > /dev/null
  done
done

for cfg in "${SYNC_CONFIGS[@]}"; do
  read -r mode size iters sync_frequency <<< "$cfg"
  for threads in "${THREADS[@]}"; do
    ./bin/sync_heavy \
      --mode "$mode" --size "$size" --iters "$iters" --threads "$threads" \
      --repeats "$REPEATS" --sync-frequency "$sync_frequency" \
      --output results/raw/sync_heavy.csv > /dev/null
  done
done

python3 scripts/summarize_results.py
python3 scripts/make_report_tables.py

echo "Experiment runs complete. Raw data: results/raw, summaries: results/summary"
