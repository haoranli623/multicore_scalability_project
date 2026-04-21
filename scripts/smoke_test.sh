#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

scripts/build.sh

mkdir -p results/raw

./bin/compute_bound --size 1024 --iters 50 --threads 1 --repeats 1 --output results/raw/smoke_compute.csv > /dev/null
./bin/memory_bound --size 200000 --iters 4 --threads 1 --repeats 1 --output results/raw/smoke_memory.csv > /dev/null
./bin/sync_heavy --mode atomic --size 5000 --iters 5 --sync-frequency 10 --threads 1 --repeats 1 --output results/raw/smoke_sync_atomic.csv > /dev/null
./bin/sync_heavy --mode barrier --size 5000 --iters 5 --sync-frequency 20 --threads 2 --repeats 1 --output results/raw/smoke_sync_barrier.csv > /dev/null

echo "Smoke tests passed."
