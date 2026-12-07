"""График STREAM triad по результатам независимых запусков."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    samples = defaultdict(list)
    with Path("results/stream.csv").open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            samples[int(row["threads"])].append(float(row["result"]))

    threads = sorted(samples)
    rates = [median(samples[count]) for count in threads]
    lower = [rate - min(samples[count]) for count, rate in zip(threads, rates)]
    upper = [max(samples[count]) - rate for count, rate in zip(threads, rates)]
    fig, ax = plt.subplots(figsize=(7, 4))
    ax.errorbar(threads, rates, yerr=[lower, upper], marker="o", capsize=4)
    ax.set_xticks(threads)
    ax.set_xlabel("Потоки")
    ax.set_ylabel("Полоса, ГБ/с")
    ax.set_title("STREAM triad")
    ax.grid(alpha=0.25)
    fig.tight_layout()
    fig.savefig("plots/stream_bandwidth.png", dpi=150)


if __name__ == "__main__":
    main()
