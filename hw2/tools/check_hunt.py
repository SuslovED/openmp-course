"""Repeat the hunt under TSan and record numerical controls."""

import csv
import os
from pathlib import Path
import re
import subprocess


def run(name, threads, size, sanitizer=False):
    suffix = "_tsan" if sanitizer else ""
    args = [f"./build/{name}{suffix}", str(size)]
    env = dict(os.environ, OMP_NUM_THREADS=str(threads), OMP_DYNAMIC="FALSE")
    if sanitizer:
        env["TSAN_OPTIONS"] = "ignore_noninstrumented_modules=1 halt_on_error=0 exitcode=66"
    return subprocess.run(args, env=env, capture_output=True, text=True, timeout=15)


def metric(output, label):
    match = re.search(rf"^{label}\s+(\S+)", output, re.MULTILINE)
    return match.group(1) if match else ""


Path("results").mkdir(exist_ok=True)
with open("results/hunt_tsan.csv", "w", newline="", encoding="utf-8") as output:
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["program", "requested_threads", "n", "rep", "warnings", "status", "result", "first_summary"])
    for index in range(1, 9):
        for threads in (2, 4):
            for repeat, size in enumerate((120, 300, 1200, 10000, 100000), start=1):
                name = f"hunt{index}"
                try:
                    process = run(name, threads, size, sanitizer=True)
                except subprocess.TimeoutExpired:
                    writer.writerow([name, threads, size, repeat, "", "timeout", "", ""])
                    continue
                summary = next(
                    (line for line in process.stderr.splitlines() if line.startswith("SUMMARY:")),
                    "",
                ).replace(f"{Path.cwd()}/", "")
                writer.writerow([name, threads, size, repeat,
                                 process.stderr.count("WARNING: ThreadSanitizer:"),
                                 process.returncode, metric(process.stdout, "RESULT"), summary])

with open("results/hunt_checks.csv", "w", newline="", encoding="utf-8") as output:
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["program", "requested_threads", "n", "rep", "result", "time_s"])
    for index in range(1, 9):
        sizes = (2_000_000,) if index == 2 else (120, 100_000)
        programs = [f"hunt{index}"] + ([f"fix{index}"] if index < 8 else [])
        for name in programs:
            for threads in (1, 2, 4):
                for size in sizes:
                    for repeat in range(1, 6):
                        process = run(name, threads, size)
                        process.check_returncode()
                        writer.writerow([name, threads, size, repeat,
                                         metric(process.stdout, "RESULT"), metric(process.stdout, "TIME")])
