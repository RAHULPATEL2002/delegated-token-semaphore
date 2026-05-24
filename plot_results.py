from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd
import seaborn as sns


ROOT = Path(__file__).resolve().parent
RESULTS = ROOT / "results"
PLOTS = ROOT / "plots"

PALETTE = {
    "Spinlock": "#d62728",
    "MutexLock": "#1f77b4",
    "SemaphoreLock": "#9467bd",
    "FutexLock": "#ff7f0e",
    "DTS": "#2ca02c",
}


def savefig(name):
    plt.tight_layout()
    plt.savefig(PLOTS / name, dpi=150)
    plt.close()


def annotate_bars(ax, fmt="{:.3f}", rotation=90):
    for container in ax.containers:
        ax.bar_label(container, fmt=fmt, fontsize=7, rotation=rotation, padding=2)


def main():
    PLOTS.mkdir(exist_ok=True)
    sns.set_theme(style="whitegrid")

    benchmark_csv = RESULTS / "benchmark_results.csv"
    ablation_csv = RESULTS / "ablation_results.csv"
    missing = [path for path in (benchmark_csv, ablation_csv) if not path.exists()]
    if missing:
        missing_names = ", ".join(str(path) for path in missing)
        raise FileNotFoundError(
            f"Missing benchmark CSV file(s): {missing_names}. "
            "Run python run_experiments.py successfully before plotting."
        )

    df = pd.read_csv(benchmark_csv)
    ablation = pd.read_csv(ablation_csv)

    medium = df[df["cs_work_ns"] == 500]
    high = df[df["cs_work_ns"] == 2000]

    plt.figure(figsize=(9, 5))
    ax = sns.lineplot(
        data=medium,
        x="num_threads",
        y="throughput",
        hue="lock_name",
        marker="o",
        palette=PALETTE,
    )
    ax.set_title("Figure 1: Throughput vs Threads (500 ns Critical Section)")
    ax.set_xlabel("Threads")
    ax.set_ylabel("Throughput (ops/sec)")
    ax.set_xticks([2, 4, 8, 16])
    ax.grid(True, alpha=0.35)
    savefig("throughput_vs_threads.png")

    plt.figure(figsize=(10, 5))
    ax = sns.barplot(
        data=medium,
        x="lock_name",
        y="avg_waiting_ms",
        hue="num_threads",
        palette="Set2",
    )
    ax.set_title("Figure 2: Average Waiting Time by Lock and Thread Count")
    ax.set_xlabel("Lock Type")
    ax.set_ylabel("Average Waiting Time (ms)")
    annotate_bars(ax, fmt="{:.4f}", rotation=90)
    savefig("avg_waiting_time.png")

    cpu = medium[medium["num_threads"] == 16].copy()
    cpu["color"] = cpu["lock_name"].map(PALETTE)
    plt.figure(figsize=(8, 4.8))
    ax = sns.barplot(data=cpu, y="lock_name", x="cpu_util", palette=cpu["color"].tolist())
    ax.set_title("Figure 3: Estimated CPU Utilization at 16 Threads")
    ax.set_xlabel("CPU Utilization (%)")
    ax.set_ylabel("Lock Type")
    for container in ax.containers:
        ax.bar_label(container, fmt="{:.1f}%", fontsize=8, padding=3)
    savefig("cpu_utilization.png")

    fair = medium[medium["num_threads"] == 16]
    plt.figure(figsize=(8, 4.8))
    colors = [PALETTE.get(lock, "#888888") for lock in fair["lock_name"]]
    ax = sns.barplot(data=fair, x="lock_name", y="fairness", palette=colors)
    ax.set_title("Figure 4: Fairness Comparison at 16 Threads")
    ax.set_xlabel("Lock Type")
    ax.set_ylabel("Fairness Score (higher is fairer)")
    ax.set_ylim(0, 1)
    annotate_bars(ax, fmt="{:.3f}", rotation=0)
    savefig("fairness_comparison.png")

    plt.figure(figsize=(9, 5))
    ax = sns.lineplot(
        data=high,
        x="num_threads",
        y="throughput",
        hue="lock_name",
        marker="o",
        palette=PALETTE,
    )
    ax.set_title("Figure 5: Scalability Under High Contention (2000 ns)")
    ax.set_xlabel("Threads")
    ax.set_ylabel("Throughput (ops/sec)")
    ax.set_xticks([2, 4, 8, 16])
    ax.grid(True, alpha=0.35)
    savefig("scalability.png")

    ablation_palette = ["#4c78a8", "#f58518", "#b279a2", "#2ca02c"]
    plt.figure(figsize=(8, 4.8))
    ax = sns.barplot(data=ablation, x="lock_name", y="throughput", palette=ablation_palette)
    ax.set_title("Figure 6: DTS Ablation Throughput")
    ax.set_xlabel("DTS Variant")
    ax.set_ylabel("Throughput (ops/sec)")
    annotate_bars(ax, fmt="{:.0f}", rotation=0)
    savefig("ablation_throughput.png")

    plt.figure(figsize=(8, 4.8))
    ax = sns.barplot(data=ablation, x="lock_name", y="fairness", palette=ablation_palette)
    ax.set_title("Figure 7: DTS Ablation Fairness")
    ax.set_xlabel("DTS Variant")
    ax.set_ylabel("Fairness Score")
    ax.set_ylim(0, 1)
    annotate_bars(ax, fmt="{:.3f}", rotation=0)
    savefig("ablation_fairness.png")

    print(f"Plots saved to {PLOTS}")


if __name__ == "__main__":
    main()
