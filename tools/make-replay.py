#!/usr/bin/env python3
"""Build the credential-free replay bundle from campaign run directories.

    make-replay.py <campaign> [<campaign> ...] [--seed N]
        -> console/data.json and console/data.js (the same data, loadable from file://)

For each campaign and each arm x fault it keeps one run (the given seed, default 1),
and only what our own software produced: kickgated's history, the guest scenario's
markers and work counters, boot markers, and the run outcome from results/. Guest
uptimes are dropped: they are virtual time and are not shown as measurements.
No QNX software or documentation is included.
"""
import glob
import json
import os
import re
import sys
import tomllib

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def campaign(camp, seed):
    res = json.load(open(os.path.join(HERE, "results", f"{camp}.json")))
    cfg = tomllib.load(open(os.path.join(HERE, "scenarios", camp, "thresholds.toml"), "rb"))
    outcomes = {(r["arm"], r["fault"], r["seed"]): r for r in res["per_run"]}
    scenarios = []
    for rd in sorted(glob.glob(os.path.join(HERE, "run", camp, f"{camp}-*-s{seed}"))):
        if not os.path.exists(os.path.join(rd, "run.json")):
            continue
        run = json.load(open(os.path.join(rd, "run.json")))
        markers, boot = [], 0
        for line in open(os.path.join(rd, "serial.log"), errors="replace").read().splitlines():
            if "Startup complete" in line:
                boot += 1
                markers.append({"boot": boot, "event": "guest-boot"})
            m = re.match(r"kg-scenario: (.*)", line)
            if m:
                markers.append({"boot": boot, "event": "scenario", "text": m.group(1)[:300]})
        hist = []
        hp = os.path.join(rd, "history.jsonl")
        if os.path.exists(hp):
            for line in open(hp, errors="replace"):
                line = line.strip()
                if line.startswith("{"):
                    try:
                        h = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    h.pop("uptime_ms", None)
                    h.pop("after_ms", None)
                    hist.append(h)
        scenarios.append({"arm": run["arm"], "fault": run["fault"], "seed": run["seed"],
                          "outcome": outcomes.get((run["arm"], run["fault"], run["seed"])),
                          "markers": markers, "history": hist})
    return {"name": camp, "version": cfg.get("version", 1), "note": res["note"], "runs": res["runs"],
            "arms": cfg["arms"], "faults": cfg["faults"], "pass": cfg.get("pass", {}),
            "table": res["table"], "arm_B_verdict": res["arm_B_verdict"], "verdicts": res.get("verdicts"),
            "false_resets_in_healthy_runs": res["false_resets_in_healthy_runs"], "scenarios": scenarios}


def main() -> int:
    args = sys.argv[1:]
    seed = 1
    if "--seed" in args:
        i = args.index("--seed"); seed = int(args[i + 1]); del args[i:i + 2]
    data = {"campaigns": [campaign(c, seed) for c in args]}
    for extra in ("oracle1", "oracle1-linux-reference"):
        p = os.path.join(HERE, "results", f"{extra}.json")
        if os.path.exists(p):
            d = json.load(open(p))
            for k in ("runs", "per_run", "pause_runs"):
                d.pop(k, None)
            data[extra.replace("-", "_")] = d
    out = os.path.join(HERE, "console")
    os.makedirs(out, exist_ok=True)
    text = json.dumps(data, indent=1)
    open(os.path.join(out, "data.json"), "w").write(text + "\n")
    open(os.path.join(out, "data.js"), "w").write("window.KICKGATE_REPLAY = " + text + ";\n")
    print(f"replay: {', '.join(f'{c['name']} ({len(c['scenarios'])} runs)' for c in data['campaigns'])}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
