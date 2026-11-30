"""Record the private CIC phase timings at several particle densities."""

import csv
import os
import subprocess
import sys


binary, variant, thread_list, repeats, full_size, destination = sys.argv[1:]
sizes = sorted({int(full_size), 1000, 10000, 100000, 1000000})
with open(destination, "w", newline="", encoding="utf-8") as output:
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["threads", "n", "rep", "deposit_s", "merge_s", "time_s"])
    for threads in thread_list.split(","):
        for size in sizes:
            for repeat in range(1, int(repeats) + 1):
                env = dict(os.environ, OMP_NUM_THREADS=threads)
                result = subprocess.check_output(
                    [binary, variant, "private-profile", str(size)], env=env, text=True
                )
                phases = {
                    key: value for key, value in map(str.split, result.splitlines()[2:])
                }
                writer.writerow(
                    [threads, size, repeat, phases["DEPOSIT"], phases["MERGE"], phases["TIME"]]
                )
