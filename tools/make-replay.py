#!/usr/bin/env python3
"""Build the credential-free replay bundle from campaign run directories.

    make-replay.py <campaign> [--seed N]   -> replay/data.json

For each arm x fault it takes one run (the given seed, default 1) and keeps only what
our own software produced: the kickgated history, the scenario markers and work
counters printed by the guest, boot markers, and the run outcome from results/.
No QNX software or documentation is included.
"""
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main() -> int:
    camp = sys.argv[1]
    seed = int(sys.argv[sys.argv.index("--seed") + 1]) if "--seed" in sys.argv else 1
    res = json.load(open(os.path.join(HERE, "results", f"{camp}.json")))
    outcomes = {(r["arm"], r["fault"], r["seed"]): r for r in res["per_run"]}
    scenarios = []
    for rd in sorted(glob.glob(os.path.join(HERE, "run", camp, f"{camp}-*-s{seed}"))):
        run = json.load(open(os.path.join(rd, "run.json")))
        serial = open(os.path.join(rd, "serial.log"), errors="replace").read().splitlines()
        markers, boot = [], 1
        for line in serial:
            if "Startup complete" in line:
                markers.append({"boot": boot, "kind": "boot"})
                boot += 1
            m = re.match(r"kg-scenario: (.*)", line)
            if m:
                markers.append({"boot": boot - 1, "kind": "scenario", "text": m.group(1)[:300]})
        hist = []
        hp = os.path.join(rd, "history.jsonl")
        if os.path.exists(hp):
            for line in open(hp):
                line = line.strip()
                if line.startswith("{"):
                    try:
                        hist.append(json.loads(line))
                    except json.JSONDecodeError:
                        pass
        scenarios.append({"arm": run["arm"], "fault": run["fault"], "seed": run["seed"],
                          "outcome": outcomes.get((run["arm"], run["fault"], run["seed"])),
                          "markers": markers, "history": hist})
    data = {"campaign": camp, "note": res["note"], "table": res["table"],
            "false_resets_in_healthy_runs": res["false_resets_in_healthy_runs"],
            "arm_B_verdict": res["arm_B_verdict"], "scenarios": scenarios}
    for extra in ("oracle1", "oracle1-linux-reference", "e1", "e1b"):
        p = os.path.join(HERE, "results", f"{extra}.json")
        if os.path.exists(p):
            d = json.load(open(p))
            d.pop("runs", None); d.pop("per_run", None); d.pop("pause_runs", None)
            data[extra.replace("-", "_")] = d
    os.makedirs(os.path.join(HERE, "replay"), exist_ok=True)
    json.dump(data, open(os.path.join(HERE, "replay", "data.json"), "w"), indent=1)
    print(f"replay/data.json: {len(scenarios)} scenarios")
    return 0


if __name__ == "__main__":
    sys.exit(main())
