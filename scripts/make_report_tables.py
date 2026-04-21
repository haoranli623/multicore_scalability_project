#!/usr/bin/env python3
import csv
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SUMMARY = os.path.join(ROOT, "results", "summary")


def csv_to_markdown(csv_path, md_path, title):
    if not os.path.exists(csv_path):
        return
    with open(csv_path, newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    if not rows:
        return

    with open(md_path, "w", encoding="utf-8") as out:
        out.write(f"# {title}\n\n")
        out.write("| " + " | ".join(rows[0]) + " |\n")
        out.write("| " + " | ".join(["---"] * len(rows[0])) + " |\n")
        for row in rows[1:]:
            out.write("| " + " | ".join(row) + " |\n")


def main():
    os.makedirs(SUMMARY, exist_ok=True)
    csv_to_markdown(
        os.path.join(SUMMARY, "best_scaling.csv"),
        os.path.join(SUMMARY, "best_scaling.md"),
        "Best Scaling",
    )
    csv_to_markdown(
        os.path.join(SUMMARY, "amdahl_holds.csv"),
        os.path.join(SUMMARY, "amdahl_holds.md"),
        "Amdahl Within 10 Percent",
    )
    csv_to_markdown(
        os.path.join(SUMMARY, "overall_comparison.csv"),
        os.path.join(SUMMARY, "overall_comparison.md"),
        "Overall Comparison",
    )


if __name__ == "__main__":
    main()
