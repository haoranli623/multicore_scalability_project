#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

QUICK=0
if [[ "${1:-}" == "--quick" ]]; then
  QUICK=1
fi

mkdir -p results/perf
scripts/build.sh > /dev/null

EVENTS=(cycles instructions cache-references cache-misses branches branch-misses)
EVENT_CSV=$(IFS=,; echo "${EVENTS[*]}")

NCPU=$(nproc)
REP_THREADS=(1)
if (( NCPU >= 8 )); then
  REP_THREADS+=(8)
fi
if (( NCPU >= 32 )); then
  REP_THREADS+=(32)
fi

if (( QUICK == 1 )); then
  COMPUTE_SIZE=8192
  COMPUTE_ITERS=700
  MEMORY_SIZE=2000000
  MEMORY_ITERS=8
  SYNC_SIZE=12000
  SYNC_ITERS=8
  RUN_REPEATS=1
else
  COMPUTE_SIZE=16384
  COMPUTE_ITERS=1400
  MEMORY_SIZE=8000000
  MEMORY_ITERS=16
  SYNC_SIZE=60000
  SYNC_ITERS=30
  RUN_REPEATS=2
fi

OUTFILE="results/perf/perf_stat.csv"
TMPDIR="results/perf/.tmp"
mkdir -p "$TMPDIR"
trap 'rm -rf "$TMPDIR" 2>/dev/null || true' EXIT

echo "benchmark,mode,size,iters,repeats,threads,sync_frequency,event,value,unit,status" > "$OUTFILE"

collect_perf() {
  local benchmark=$1
  local mode=$2
  local size=$3
  local iters=$4
  local repeats=$5
  local threads=$6
  local sync_frequency=$7
  shift 7

  local stdout_file="$TMPDIR/${benchmark}_${mode}_${threads}.stdout"
  local stderr_file="$TMPDIR/${benchmark}_${mode}_${threads}.stderr"

  set +e
  "$@" > "$stdout_file" 2> /dev/null
  local bench_status=$?
  set -e
  if (( bench_status != 0 )); then
    echo "warning: benchmark failed for perf collection: $benchmark $mode threads=$threads" >&2
    return
  fi

  set +e
  perf stat -x, -e "$EVENT_CSV" "$@" > /dev/null 2> "$stderr_file"
  local perf_status=$?
  set -e

  local parsed_any=0
  if [[ -s "$stderr_file" ]]; then
    while IFS=, read -r value unit event _rest; do
      if [[ -z "${event:-}" ]]; then
        continue
      fi
      if [[ "$value" == "<not supported>" || "$value" == "<not counted>" ]]; then
        echo "$benchmark,$mode,$size,$iters,$repeats,$threads,$sync_frequency,$event,$value,$unit,unsupported" >> "$OUTFILE"
        continue
      fi
      if [[ "$value" =~ ^[0-9] ]]; then
        parsed_any=1
        echo "$benchmark,$mode,$size,$iters,$repeats,$threads,$sync_frequency,$event,$value,$unit,ok" >> "$OUTFILE"
      fi
    done < "$stderr_file"
  fi

  if (( perf_status != 0 || parsed_any == 0 )); then
    for event in "${EVENTS[@]}"; do
      local single_stderr="$TMPDIR/${benchmark}_${mode}_${threads}_${event}.stderr"
      set +e
      perf stat -x, -e "$event" "$@" > /dev/null 2> "$single_stderr"
      local event_status=$?
      set -e
      if [[ -s "$single_stderr" ]]; then
        local line
        line=$(awk -F, '($1 ~ /^[0-9]/ || $1 ~ /^<not/) && $3 != "" {print $0; exit}' "$single_stderr")
        if [[ -n "$line" ]]; then
          local value
          local unit
          local ev
          value=$(echo "$line" | awk -F, '{print $1}')
          unit=$(echo "$line" | awk -F, '{print $2}')
          ev=$(echo "$line" | awk -F, '{print $3}')
          if [[ "$value" == "<not supported>" || "$value" == "<not counted>" || $event_status -ne 0 ]]; then
            echo "$benchmark,$mode,$size,$iters,$repeats,$threads,$sync_frequency,$ev,$value,$unit,unsupported" >> "$OUTFILE"
          elif [[ "$value" =~ ^[0-9] ]]; then
            echo "$benchmark,$mode,$size,$iters,$repeats,$threads,$sync_frequency,$ev,$value,$unit,ok" >> "$OUTFILE"
          fi
        fi
      fi
    done
  fi
}

for threads in "${REP_THREADS[@]}"; do
  collect_perf "compute_bound" "none" "$COMPUTE_SIZE" "$COMPUTE_ITERS" "$RUN_REPEATS" "$threads" 0 \
    ./bin/compute_bound --size "$COMPUTE_SIZE" --iters "$COMPUTE_ITERS" --threads "$threads" --repeats "$RUN_REPEATS"

  collect_perf "memory_bound" "none" "$MEMORY_SIZE" "$MEMORY_ITERS" "$RUN_REPEATS" "$threads" 0 \
    ./bin/memory_bound --size "$MEMORY_SIZE" --iters "$MEMORY_ITERS" --threads "$threads" --repeats "$RUN_REPEATS"

  collect_perf "sync_heavy" "atomic" "$SYNC_SIZE" "$SYNC_ITERS" "$RUN_REPEATS" "$threads" 4 \
    ./bin/sync_heavy --mode atomic --size "$SYNC_SIZE" --iters "$SYNC_ITERS" --threads "$threads" --repeats "$RUN_REPEATS" --sync-frequency 4

  collect_perf "sync_heavy" "barrier" "$SYNC_SIZE" "$SYNC_ITERS" "$RUN_REPEATS" "$threads" 32 \
    ./bin/sync_heavy --mode barrier --size "$SYNC_SIZE" --iters "$SYNC_ITERS" --threads "$threads" --repeats "$RUN_REPEATS" --sync-frequency 32
done

echo "Perf data written to $OUTFILE"
