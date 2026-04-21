#!/usr/bin/env python3
import csv
import glob
import os
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW_DIR = os.path.join(ROOT, "results", "raw")
SUMMARY_DIR = os.path.join(ROOT, "results", "summary")
os.makedirs(SUMMARY_DIR, exist_ok=True)


def clamp01(x: float) -> float:
    if x < 0.0:
        return 0.0
    if x > 1.0:
        return 1.0
    return x


def predicted_speedup(f: float, p: int) -> float:
    p = max(1, p)
    f = clamp01(f)
    return 1.0 / ((1.0 - f) + f / float(p))


def parse_rows():
    rows = []
    expected_files = ("compute_bound.csv", "memory_bound.csv", "sync_heavy.csv")
    for path in sorted(glob.glob(os.path.join(RAW_DIR, "*.csv"))):
        if os.path.basename(path) not in expected_files:
            continue
        with open(path, newline="", encoding="utf-8") as f:
            reader = csv.DictReader(f)
            for r in reader:
                try:
                    row = {
                        "benchmark": r["benchmark"],
                        "mode": r.get("mode", "none") or "none",
                        "size": int(r["size"]),
                        "iters": int(r["iters"]),
                        "repeats": int(r["repeats"]),
                        "threads": int(r["threads"]),
                        "sync_frequency": int(r.get("sync_frequency", "0") or 0),
                        "runtime_sec": float(r["runtime_sec"]),
                        "total_runtime_sec": float(r.get("total_runtime_sec", r["runtime_sec"])),
                        "serial_overhead_sec": float(r.get("serial_overhead_sec", "0.0")),
                        "checksum": float(r.get("checksum", "0.0")),
                    }
                    rows.append(row)
                except (ValueError, KeyError):
                    continue
    return rows


def key_config(r):
    return (
        r["benchmark"],
        r["mode"],
        r["size"],
        r["iters"],
        r["repeats"],
        r["sync_frequency"],
    )


def write_csv(path, fieldnames, rows):
    with open(path, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        for row in rows:
            writer.writerow(row)


def format_float(x, digits=4):
    return f"{x:.{digits}f}"


def main():
    rows = parse_rows()
    if not rows:
        raise SystemExit("No experiment CSV rows found. Expected files: compute_bound.csv, memory_bound.csv, sync_heavy.csv")

    grouped = defaultdict(list)
    for r in rows:
        grouped[key_config(r)].append(r)

    detailed = []
    per_benchmark = defaultdict(list)

    for cfg, cfg_rows in sorted(grouped.items()):
        baseline_rows = [r for r in cfg_rows if r["threads"] == 1]
        if not baseline_rows:
            continue

        baseline = baseline_rows[0]
        t1_kernel = baseline["runtime_sec"]
        t1_total = baseline["total_runtime_sec"]
        t_serial = baseline["serial_overhead_sec"]

        if t1_kernel <= 0.0 or t1_total <= 0.0:
            continue

        # F definition required by project:
        # F = clamp((T1_total - T_serial) / T1_total)
        f = clamp01((t1_total - t_serial) / t1_total)

        for r in sorted(cfg_rows, key=lambda x: x["threads"]):
            measured_kernel = t1_kernel / r["runtime_sec"] if r["runtime_sec"] > 0.0 else 0.0
            measured_total = t1_total / r["total_runtime_sec"] if r["total_runtime_sec"] > 0.0 else 0.0
            predicted = predicted_speedup(f, r["threads"])
            error_total_pct = 0.0
            if measured_total > 0.0:
                error_total_pct = abs(predicted - measured_total) / measured_total * 100.0
            holds_total = "yes" if error_total_pct <= 10.0 else "no"

            out = {
                "benchmark": r["benchmark"],
                "mode": r["mode"],
                "size": r["size"],
                "iters": r["iters"],
                "repeats": r["repeats"],
                "sync_frequency": r["sync_frequency"],
                "threads": r["threads"],
                "kernel_runtime_sec": f"{r['runtime_sec']:.9f}",
                "total_runtime_sec": f"{r['total_runtime_sec']:.9f}",
                "t1_kernel_runtime_sec": f"{t1_kernel:.9f}",
                "t1_total_runtime_sec": f"{t1_total:.9f}",
                "t_serial_sec": f"{t_serial:.9f}",
                "parallel_fraction_f": f"{f:.6f}",
                "predicted_speedup": f"{predicted:.6f}",
                "measured_total_speedup": f"{measured_total:.6f}",
                "measured_kernel_speedup": f"{measured_kernel:.6f}",
                "error_total_pct": f"{error_total_pct:.4f}",
                "amdahl_within_10pct_total": holds_total,
                "checksum": f"{r['checksum']:.12e}",
            }
            detailed.append(out)
            per_benchmark[(r["benchmark"], r["mode"])].append(out)

    detailed_path = os.path.join(SUMMARY_DIR, "speedup_detailed.csv")
    write_csv(
        detailed_path,
        [
            "benchmark",
            "mode",
            "size",
            "iters",
            "repeats",
            "sync_frequency",
            "threads",
            "kernel_runtime_sec",
            "total_runtime_sec",
            "t1_kernel_runtime_sec",
            "t1_total_runtime_sec",
            "t_serial_sec",
            "parallel_fraction_f",
            "predicted_speedup",
            "measured_total_speedup",
            "measured_kernel_speedup",
            "error_total_pct",
            "amdahl_within_10pct_total",
            "checksum",
        ],
        detailed,
    )

    best_scaling_rows = []
    holds_rows = []
    overall_rows = []

    for (benchmark, mode), items in sorted(per_benchmark.items()):
        best = max(items, key=lambda x: float(x["measured_total_speedup"]))
        yes_count = sum(1 for x in items if x["amdahl_within_10pct_total"] == "yes")
        total = len(items)
        hold_ratio = (100.0 * yes_count / total) if total else 0.0
        avg_error = sum(float(x["error_total_pct"]) for x in items) / total if total else 0.0

        best_scaling_rows.append(
            {
                "benchmark": benchmark,
                "mode": mode,
                "best_threads": best["threads"],
                "best_measured_total_speedup": best["measured_total_speedup"],
                "best_measured_kernel_speedup": best["measured_kernel_speedup"],
                "best_predicted_speedup": best["predicted_speedup"],
                "best_error_total_pct": best["error_total_pct"],
            }
        )

        holds_rows.append(
            {
                "benchmark": benchmark,
                "mode": mode,
                "runs_within_10pct": yes_count,
                "total_runs": total,
                "within_10pct_percent": f"{hold_ratio:.2f}",
            }
        )

        overall_rows.append(
            {
                "benchmark": benchmark,
                "mode": mode,
                "avg_error_pct": f"{avg_error:.4f}",
                "max_measured_total_speedup": best["measured_total_speedup"],
                "hold_rate_pct": f"{hold_ratio:.2f}",
            }
        )

    write_csv(
        os.path.join(SUMMARY_DIR, "best_scaling.csv"),
        [
            "benchmark",
            "mode",
            "best_threads",
            "best_measured_total_speedup",
            "best_measured_kernel_speedup",
            "best_predicted_speedup",
            "best_error_total_pct",
        ],
        best_scaling_rows,
    )

    write_csv(
        os.path.join(SUMMARY_DIR, "amdahl_holds.csv"),
        ["benchmark", "mode", "runs_within_10pct", "total_runs", "within_10pct_percent"],
        holds_rows,
    )

    write_csv(
        os.path.join(SUMMARY_DIR, "overall_comparison.csv"),
        ["benchmark", "mode", "avg_error_pct", "max_measured_total_speedup", "hold_rate_pct"],
        overall_rows,
    )

    with open(os.path.join(SUMMARY_DIR, "best_scaling_table.txt"), "w", encoding="utf-8") as f:
        f.write("Per-benchmark best scaling\n")
        f.write(
            "benchmark,mode,best_threads,best_measured_total_speedup,"
            "best_measured_kernel_speedup,best_predicted_speedup,best_error_total_pct\n"
        )
        for r in best_scaling_rows:
            f.write(
                f"{r['benchmark']},{r['mode']},{r['best_threads']},"
                f"{format_float(float(r['best_measured_total_speedup']))},"
                f"{format_float(float(r['best_measured_kernel_speedup']))},"
                f"{format_float(float(r['best_predicted_speedup']))},"
                f"{format_float(float(r['best_error_total_pct']))}\n"
            )

    with open(os.path.join(SUMMARY_DIR, "amdahl_holds_table.txt"), "w", encoding="utf-8") as f:
        f.write("Per-benchmark Amdahl-within-10% counts\n")
        f.write("benchmark,mode,runs_within_10pct,total_runs,within_10pct_percent\n")
        for r in holds_rows:
            f.write(
                f"{r['benchmark']},{r['mode']},{r['runs_within_10pct']},"
                f"{r['total_runs']},{r['within_10pct_percent']}\n"
            )

    with open(os.path.join(SUMMARY_DIR, "overall_comparison_table.txt"), "w", encoding="utf-8") as f:
        f.write("Overall comparison across benchmark classes\n")
        f.write("benchmark,mode,avg_error_pct,max_measured_total_speedup,hold_rate_pct\n")
        for r in overall_rows:
            f.write(
                f"{r['benchmark']},{r['mode']},{r['avg_error_pct']},"
                f"{r['max_measured_total_speedup']},{r['hold_rate_pct']}\n"
            )

    print(f"Wrote {len(detailed)} detailed rows to {detailed_path}")


if __name__ == "__main__":
    main()
