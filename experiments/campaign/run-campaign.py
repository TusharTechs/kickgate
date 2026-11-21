#!/usr/bin/env python3
"""Run a pre-registered campaign matrix with several QEMU guests in parallel.

    run-campaign.py <campaign-name> [--parallel N] [--only ARM:FAULT,...]

Reads the matrix and seed counts from scenarios/<campaign>/thresholds.toml.
"""
import concurrent.futures as cf
import os
import subprocess
import sys
import tomllib

HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def main() -> int:
    camp = sys.argv[1]
    par = 4
    only = None
    args = sys.argv[2:]
    while args:
        a = args.pop(0)
        if a == "--parallel":
            par = int(args.pop(0))
        elif a == "--only":
            only = set(args.pop(0).split(","))
    with open(os.path.join(HERE, "scenarios", camp, "thresholds.toml"), "rb") as fh:
        cfg = tomllib.load(fh)
    jobs = []
    for arm, faults in cfg["matrix"].items():
        if arm == "seeds":
            continue
        for fault in faults:
            if only and f"{arm}:{fault}" not in only:
                continue
            for seed in range(1, cfg["matrix"]["seeds"][arm] + 1):
                done = os.path.join(HERE, "run", camp, f"{camp}-{arm}-{fault}-s{seed}", "run.json")
                if os.path.exists(done):
                    continue          # resume: finished runs are kept, never repeated
                jobs.append((arm, fault, seed))
    # interleave arms so partial results are balanced
    jobs.sort(key=lambda j: (j[2], j[1], j[0]))
    print(f"{len(jobs)} runs, {par} in parallel", flush=True)

    ports = list(range(2400, 2400 + par))

    def run(idx_job):
        idx, (arm, fault, seed) = idx_job
        port = ports[idx % par]
        out = subprocess.run([os.path.join(HERE, "experiments/campaign/run-one.sh"), camp, arm, fault, str(seed), str(port)],
                             capture_output=True, text=True)
        return out.stdout.strip().splitlines()[-1] if out.stdout.strip() else f"{arm}-{fault}-s{seed} no output"

    # each worker keeps its own port: map jobs round-robin onto workers
    buckets = [[] for _ in range(par)]
    for i, j in enumerate(jobs):
        buckets[i % par].append((i % par, j))

    def worker(bucket):
        for item in bucket:
            print(run(item), flush=True)

    with cf.ThreadPoolExecutor(max_workers=par) as ex:
        list(ex.map(worker, buckets))
    return 0


if __name__ == "__main__":
    sys.exit(main())
