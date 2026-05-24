import os
import platform
import sys
from datetime import datetime
from pathlib import Path

import pandas as pd


ROOT = Path(__file__).resolve().parent
RESULTS = ROOT / "results"
PLOTS = ROOT / "plots"


def markdown_table(df):
    headers = list(df.columns)
    rows = []
    for _, row in df.iterrows():
        values = []
        for header in headers:
            value = row[header]
            if isinstance(value, float):
                values.append(f"{value:.6f}")
            else:
                values.append(str(value))
        rows.append(values)

    lines = [
        "| " + " | ".join(headers) + " |",
        "| " + " | ".join(["---"] * len(headers)) + " |",
    ]
    for row in rows:
        lines.append("| " + " | ".join(row) + " |")
    return "\n".join(lines)


def main():
    benchmark_csv = RESULTS / "benchmark_results.csv"
    ablation_csv = RESULTS / "ablation_results.csv"
    missing = [path for path in (benchmark_csv, ablation_csv) if not path.exists()]
    if missing:
        missing_names = ", ".join(str(path) for path in missing)
        raise FileNotFoundError(
            f"Missing benchmark CSV file(s): {missing_names}. "
            "Run python run_experiments.py successfully before generating the report."
        )

    benchmark = pd.read_csv(benchmark_csv)
    ablation = pd.read_csv(ablation_csv)

    summary = benchmark[(benchmark["num_threads"] == 16) & (benchmark["cs_work_ns"] == 500)].copy()
    summary = summary[
        [
            "lock_name",
            "throughput",
            "avg_waiting_ms",
            "variance",
            "fairness",
            "cpu_util",
            "total_ops",
        ]
    ]

    best_lock = summary.sort_values("throughput", ascending=False).iloc[0]["lock_name"]
    fair_lock = summary.sort_values("fairness", ascending=False).iloc[0]["lock_name"]
    wait_lock = summary.sort_values("avg_waiting_ms").iloc[0]["lock_name"]
    cpu_lock = summary.sort_values("cpu_util").iloc[0]["lock_name"]

    high_contention = benchmark[(benchmark["num_threads"] == 16) & (benchmark["cs_work_ns"] == 2000)].copy()
    high_best_lock = high_contention.sort_values("throughput", ascending=False).iloc[0]["lock_name"]

    plots = [
        ("Throughput vs Threads", "throughput_vs_threads.png",
         "At the 500 ns critical-section size, MutexLock delivers the highest throughput on this Windows run. DTS does not win this figure; its per-request delegation overhead is visible at this short critical-section duration."),
        ("Average Waiting Time", "avg_waiting_time.png",
         "The waiting-time chart shows how each mechanism behaves as contention increases across the thread-count groups."),
        ("CPU Utilization", "cpu_utilization.png",
         "Spinlock consumes CPU while waiting; blocking and delegated mechanisms reduce wasted processor time."),
        ("Fairness Comparison", "fairness_comparison.png",
         "The fairness score captures wait-time dispersion. FIFO delegation should keep DTS competitive by avoiding queue reordering."),
        ("Scalability", "scalability.png",
         f"Under the 2000 ns critical section, the best 16-thread throughput is measured for {high_best_lock}. DTS is competitive here because delegation amortizes handoff overhead as contention rises."),
        ("Ablation Throughput", "ablation_throughput.png",
         "The ablation chart isolates the value of delegation, batching, and FIFO service."),
        ("Ablation Fairness", "ablation_fairness.png",
         "The fairness ablation highlights the cost of non-FIFO selection relative to ordered delegation."),
    ]

    lines = [
        "# Delegated Token Semaphore Experimental Report",
        "",
        f"Date: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}",
        "",
        "## System Info",
        "",
        f"- OS: {platform.platform()}",
        f"- CPU count: {os.cpu_count()}",
        f"- Python: {sys.version.split()[0]}",
        "",
        "## Summary Table: 16 Threads, 500 ns Critical Section",
        "",
        markdown_table(summary),
        "",
        "## Key Findings",
        "",
        f"- Highest measured throughput in the 16-thread, 500 ns summary: {best_lock}.",
        f"- Lowest average waiting time in the same summary: {wait_lock}.",
        f"- Lowest estimated CPU utilization in the same summary: {cpu_lock}.",
        f"- Highest fairness score in the same summary: {fair_lock}.",
        "- In this run, DTS is not the throughput winner at 500 ns; its strongest measured advantages are lower waiting time and lower CPU consumption.",
        "",
    ]

    for title, image, paragraph in plots:
        lines.extend([
            f"## {title}",
            "",
            paragraph,
            "",
            f"![{title}](../plots/{image})",
            "",
        ])

    lines.extend([
        "## Ablation Study Table",
        "",
        markdown_table(ablation),
        "",
        "## Conclusion",
        "",
        "These measurements do not support the blanket claim that DTS wins throughput across all configurations. On this Windows system, MutexLock is fastest at the 16-thread, 500 ns setting, while DTS shows its clearest advantages in lower average waiting time and lower estimated CPU utilization. The full DTS variant uses FIFO delegation and a bounded batch, reducing repeated handoffs under contention, but its promise/future delegation path adds overhead for very short critical sections. The ablation results separate this behavior from token-only locking, single-request batching, and non-FIFO selection.",
        "",
    ])

    report_path = RESULTS / "experiment_report.md"
    report_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"Report written to {report_path}")


if __name__ == "__main__":
    main()
