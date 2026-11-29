#!/usr/bin/env python3
"""Summarise a campaign against its pre-registered thresholds.

    summarize.py <campaign>    -> results/<campaign>.json and docs/results-<campaign>.md

Outcomes are functional behaviour of Kickgate on QNX 8.0 in QEMU (virtual time), measured
independently of kickgated (shared-memory work counters, serial boot count, cause file).
"""
import collections
import glob
import json
import os
import re
import sys
import tomllib

HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SVCS = ["sampler", "uplink", "writer"]


def outcome(rd):
    run = json.load(open(os.path.join(rd, "run.json")))
    serial = open(os.path.join(rd, "serial.log"), errors="replace").read()
    boots = serial.count("Startup complete")
    w0 = re.findall(r"kg-scenario: work0 (\{.*\})", serial)
    w1 = re.findall(r"kg-scenario: work1 (\{.*\})", serial)
    causes = re.findall(r"kg-scenario: cause (.*)", serial)
    working, stalled = None, []
    if w0 and w1:
        a, b = json.loads(w0[-1]), json.loads(w1[-1])
        stalled = [s for s in SVCS if not (b.get(s, -1) > a.get(s, -1) >= 0)]
        working = not stalled
    cause_txt = causes[-1].strip() if causes else "none"
    cause = None if cause_txt == "none" else cause_txt
    fault = run["fault"]
    cause_ok = False
    if cause:
        if fault in ("F2", "F3", "F5", "F1"):
            cause_ok = '"service":"' in cause
        elif fault == "F4":
            cause_ok = "watchdog-driver" in cause
    # literal reading of the pre-registered rule: the cause names where the fault came from
    # (F2/F5: the faulted service 'uplink'; F3: the runaway job; F4: the watchdog driver)
    origin_ok = False
    if cause:
        if fault in ("F2", "F5"):
            origin_ok = '"service":"uplink"' in cause
        elif fault == "F3":
            origin_ok = '"culprit"' in cause
        elif fault == "F4":
            origin_ok = "watchdog-driver" in cause
    return {
        "arm": run["arm"], "fault": fault, "seed": run["seed"], "end": run["end"],
        "hw_resets": max(0, boots - 1), "station_working": working, "stalled_services": stalled,
        "cause_recorded": cause_ok, "cause_names_origin": origin_ok, "cause": json.loads(cause) if cause and cause.startswith("{") else cause,
    }


def judge(fault, r, literal=False):
    if fault == "F3":
        return bool(r["station_working"]) and r["hw_resets"] == 1 and (r["cause_names_origin"] if literal else r["cause_recorded"])
    return bool(r["station_working"]) and r["hw_resets"] == 0


# ------------------------------------------------------------------ campaign 2 (version = 2)

def advanced(a, b):
    """services whose work counter did not advance from sample a to sample b"""
    return [s for s in SVCS if not (b.get(s, -1) > a.get(s, -1) >= 0)]


def outcome2(rd):
    run = json.load(open(os.path.join(rd, "run.json")))
    serial = open(os.path.join(rd, "serial.log"), errors="replace").read()
    boots = serial.count("Startup complete")
    last = lambda tag: (re.findall(r"kg-scenario: " + tag + r" (\{.*\})", serial) or [None])[-1]
    w0, w1, m0, m1 = last("work0"), last("work1"), last("mid0"), last("mid1")
    end_stalled = advanced(json.loads(w0), json.loads(w1)) if w0 and w1 else None
    mid_stalled = advanced(json.loads(m0), json.loads(m1)) if m0 and m1 else None
    events = []
    hp = os.path.join(rd, "history.jsonl")
    if os.path.exists(hp):
        for line in open(hp, errors="replace"):
            try:
                events.append(json.loads(line))
            except ValueError:
                pass
    scans = [e for e in events if e.get("event") == "simultaneous-stall"]
    demoted = any(e.get("action") == "demoted" and (e.get("culprit") or {}).get("name") == "kgctl" for e in scans)
    causes = re.findall(r"kg-scenario: cause (.*)", serial)
    cause_txt = causes[-1].strip() if causes else "none"
    return {
        "arm": run["arm"], "fault": run["fault"], "seed": run["seed"], "end": run["end"],
        "hw_resets": max(0, boots - 1),
        "working_during": None if mid_stalled is None else not mid_stalled, "stalled_during": mid_stalled,
        "working_end": None if end_stalled is None else not end_stalled, "stalled_end": end_stalled,
        "scans": len(scans), "demoted_culprit": demoted,
        # validity check (added 2026-11-29, after campaign 3; it changes no pass rule): did the injected
        # fault draw any reaction from kickgated? A fault that never reached the station tests nothing.
        "reacted": any(e.get("event") in ("restart-service", "restart-group", "simultaneous-stall", "stop-kicking",
                                          "watchdog-driver-reconnected") for e in events),
        "scan_actions": [e.get("action") for e in scans],
        "cause": json.loads(cause_txt) if cause_txt.startswith("{") else (None if cause_txt == "none" else cause_txt),
    }


def judge2(fault, r):
    """the pre-registered pass rule for a judged arm (scenarios/<campaign>/thresholds.toml [pass];
    F4 was added for campaign 3, before its runs)"""
    ok_end = bool(r["working_end"]) and r["hw_resets"] == 0
    if fault in ("H", "F2"):
        return ok_end and r["scans"] == 0
    if fault in ("F3", "F3p"):
        return ok_end and bool(r["working_during"]) and r["demoted_culprit"]
    if fault in ("F6", "F4"):
        return ok_end
    return False


def main2(camp, cfg) -> int:
    runs = [outcome2(d) for d in sorted(glob.glob(os.path.join(HERE, "run", camp, f"{camp}-*")))
            if os.path.exists(os.path.join(d, "run.json"))]
    cells = collections.defaultdict(list)
    for r in runs:
        cells[(r["arm"], r["fault"])].append(r)
    count = lambda rs, k: sum(1 for r in rs if r[k])
    table = []
    for (arm, fault), rs in sorted(cells.items()):
        table.append({
            "arm": arm, "fault": fault, "runs": len(rs),
            "working_during": count(rs, "working_during"), "working_end": count(rs, "working_end"),
            "hw_reset": sum(1 for r in rs if r["hw_resets"] > 0),
            "with_scan": sum(1 for r in rs if r["scans"] > 0), "demoted_culprit": count(rs, "demoted_culprit"),
            "meets_B_rule": sum(1 for r in rs if judge2(fault, r)),
            "incomplete": sum(1 for r in rs if r["working_end"] is None),
            "fault_drew_reaction": sum(1 for r in rs if r.get("reacted")),
        })
    judged = cfg.get("judged_arms", ["B"])
    verdicts = {a: {row["fault"]: {"pass_runs": row["meets_B_rule"], "runs": row["runs"],
                                   "pass": row["runs"] > 0 and row["meets_B_rule"] >= 9 * row["runs"] / 10
                                           and not (row["fault"] != "H" and row["fault_drew_reaction"] == 0),
                                   "not_tested": row["fault"] != "H" and row["fault_drew_reaction"] == 0}
                    for row in table if row["arm"] == a} for a in judged}
    verdict = verdicts.get("B", {})
    false_resets = sum(r["hw_resets"] for r in runs if r["fault"] == "H")
    out = {"campaign": camp,
           "note": "Functional outcomes of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, icount); not QNX performance measurements.",
           "runs": len(runs), "table": table, "arm_B_verdict": verdict,
           "false_resets_in_healthy_runs": false_resets, "per_run": runs}
    if judged != ["B"]:
        out["verdicts"] = verdicts
    os.makedirs(os.path.join(HERE, "results"), exist_ok=True)
    json.dump(out, open(os.path.join(HERE, "results", f"{camp}.json"), "w"), indent=1)

    lines = [f"# {camp} results", "",
             "Generated by `experiments/campaign/summarize.py` from the run directories. Thresholds and this scoring "
             f"code were committed before the first run (`scenarios/{camp}/thresholds.toml`). Outcomes are functional "
             "behaviour of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, `-icount`); work is observed independently of "
             "kickgated. They are not QNX performance measurements.", "",
             "| Arm | Fault | Runs | Working during the fault | Working at the end | Hardware reset | Culprit scan | Hog named and demoted | Fault drew a reaction |",
             "|---|---|---|---|---|---|---|---|---|"]
    for row in table:
        n = row["runs"]
        lines.append(f"| {row['arm']} | {row['fault']} | {n} | {row['working_during']}/{n} | {row['working_end']}/{n} | "
                     f"{row['hw_reset']}/{n} | {row['with_scan']}/{n} | {row['demoted_culprit']}/{n} | "
                     f"{'–' if row['fault'] == 'H' else str(row['fault_drew_reaction']) + '/' + str(n)} |")
    lines += ["", f"False resets across all healthy (H) runs: **{false_resets}**"]
    for a, vs in verdicts.items():
        lines += ["", f"Arm {a} against the pre-registered rules:", ""]
        for f, v in sorted(vs.items()):
            if v.get("not_tested"):
                lines.append(f"- {f}: NOT TESTED — the injected fault drew no reaction in any run, so the "
                             f"{v['pass_runs']}/{v['runs']} that meet the rule are not counted ({cfg['pass'][f]})")
            else:
                lines.append(f"- {f}: {v['pass_runs']}/{v['runs']} — {'pass' if v['pass'] else 'FAIL'} ({cfg['pass'][f]})")
    notes = os.path.join(HERE, "scenarios", camp, "disclosures.md")
    if os.path.exists(notes):
        lines += ["", open(notes).read().strip()]
    lines += ["", "Arms:", ""] + [f"- **{k}**: {v}" for k, v in cfg["arms"].items()]
    lines += ["", "Faults:", ""] + [f"- **{k}**: {v}" for k, v in cfg["faults"].items()]
    if cfg.get("expected_contrasts"):
        lines += ["", "Expected contrasts (stated before running):", ""] + [f"- **{k}**: {v}" for k, v in cfg["expected_contrasts"].items()]
    open(os.path.join(HERE, "docs", f"results-{camp}.md"), "w").write("\n".join(lines) + "\n")
    print("\n".join(lines[4:4 + len(table) + 2 + 4 + len(verdict)]))
    return 0


# ------------------------------------------------------------------ campaign 4 (version = 4)

def outcome4(rd):
    r = outcome2(rd)
    events = []
    hp = os.path.join(rd, "history.jsonl")
    if os.path.exists(hp):
        for line in open(hp, errors="replace"):
            try:
                events.append(json.loads(line))
            except ValueError:
                pass
    culprits = [{"name": (e.get("culprit") or {}).get("name"), "via": ((e.get("culprit") or {}).get("via_server") or {}).get("name"),
                 "action": e.get("action")} for e in events if e.get("event") == "simultaneous-stall"]
    boots = [e for e in events if e.get("event") == "boot" and e.get("previous_reset") == "watchdog"]
    causes = [(b.get("previous_cause") or {}) if isinstance(b.get("previous_cause"), dict) else {} for b in boots]
    r.update({"culprits": culprits, "degraded": any(b.get("degraded") for b in boots),
              "causes_name_uplink": bool(causes) and all("uplink" in (c.get("stalled") or [c.get("service")]) for c in causes),
              "n_causes": len(causes)})
    return r


def judge4(fault, r):
    """the pre-registered pass rule (scenarios/campaign4/thresholds.toml [pass])"""
    ok = bool(r["working_end"]) and r["hw_resets"] == 0
    cs = r["culprits"]
    if fault == "F7":
        return ok and bool(r["working_during"]) and any(c["name"] == "logpack" and c["action"] in ("demoted", "stopped") for c in cs)
    if fault == "F8":
        return (ok and bool(r["working_during"]) and any(c["name"] == "confq" and c["via"] == "confd" for c in cs)
                and not any(c["name"] == "confd" for c in cs))
    if fault == "F9":
        return ok and any(c["name"] == "logpack" and c["action"] == "stopped" for c in cs)
    if fault == "F10":
        return ok and bool(r["working_during"]) and r["scans"] == 0
    if fault == "F11":
        return (r["hw_resets"] == 3 and r["degraded"] and r["causes_name_uplink"] and r["n_causes"] == 3
                and r["stalled_end"] == ["uplink"])
    return False


def main4(camp, cfg) -> int:
    runs = [outcome4(d) for d in sorted(glob.glob(os.path.join(HERE, "run", camp, f"{camp}-*")))
            if os.path.exists(os.path.join(d, "run.json"))]
    cells = collections.defaultdict(list)
    for r in runs:
        cells[(r["arm"], r["fault"])].append(r)
    table = []
    for (arm, fault), rs in sorted(cells.items()):
        n = len(rs)
        table.append({"arm": arm, "fault": fault, "runs": n,
                      "working_during": sum(1 for r in rs if r["working_during"]),
                      "working_end": sum(1 for r in rs if r["working_end"]),
                      "hw_reset": sum(1 for r in rs if r["hw_resets"] > 0),
                      "with_scan": sum(1 for r in rs if r["scans"] > 0),
                      "demoted_culprit": sum(1 for r in rs if any(c["action"] in ("demoted", "stopped") for c in r["culprits"])),
                      "stopped": sum(1 for r in rs if any(c["action"] == "stopped" for c in r["culprits"])),
                      "degraded": sum(1 for r in rs if r["degraded"]),
                      "meets_rule": sum(1 for r in rs if judge4(fault, r))})
    verdicts = {a: {row["fault"]: {"pass_runs": row["meets_rule"], "runs": row["runs"],
                                   "pass": row["runs"] > 0 and row["meets_rule"] >= 9 * row["runs"] / 10}
                    for row in table if row["arm"] == a} for a in cfg.get("judged_arms", ["B"])}
    out = {"campaign": camp, "version": 4,
           "note": "Functional outcomes of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, icount); not QNX performance measurements.",
           "runs": len(runs), "table": table, "arm_B_verdict": verdicts.get("B", {}), "verdicts": verdicts,
           "false_resets_in_healthy_runs": None, "per_run": runs}
    json.dump(out, open(os.path.join(HERE, "results", f"{camp}.json"), "w"), indent=1)
    lines = [f"# {camp} results", "",
             "Generated by `experiments/campaign/summarize.py` (outcome4/judge4) from the run directories. Thresholds and "
             f"scoring code were committed before the first run (`scenarios/{camp}/thresholds.toml`). Functional behaviour "
             "of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, `-icount`); not QNX performance measurements.", "",
             "| Arm | Fault | Runs | Working during | Working at the end | Hardware reset | Culprit scan | Culprit lowered or paused | Paused | Degraded |",
             "|---|---|---|---|---|---|---|---|---|---|"]
    for row in table:
        n = row["runs"]
        lines.append(f"| {row['arm']} | {row['fault']} | {n} | {row['working_during']}/{n} | {row['working_end']}/{n} | "
                     f"{row['hw_reset']}/{n} | {row['with_scan']}/{n} | {row['demoted_culprit']}/{n} | {row['stopped']}/{n} | {row['degraded']}/{n} |")
    for a, vs in verdicts.items():
        lines += ["", f"Arm {a} against the pre-registered rules:", ""]
        for f, v in sorted(vs.items()):
            lines.append(f"- {f}: {v['pass_runs']}/{v['runs']} — {'pass' if v['pass'] else 'FAIL'} ({cfg['pass'][f]})")
    notes = os.path.join(HERE, "scenarios", camp, "disclosures.md")
    if os.path.exists(notes):
        lines += ["", open(notes).read().strip()]
    lines += ["", "Arms:", ""] + [f"- **{k}**: {v}" for k, v in cfg["arms"].items()]
    lines += ["", "Faults:", ""] + [f"- **{k}**: {v}" for k, v in cfg["faults"].items()]
    open(os.path.join(HERE, "docs", f"results-{camp}.md"), "w").write("\n".join(lines) + "\n")
    print("\n".join(lines[4:4 + len(table) + 2]))
    return 0


def main() -> int:
    camp = sys.argv[1]
    cfg = tomllib.load(open(os.path.join(HERE, "scenarios", camp, "thresholds.toml"), "rb"))
    if cfg.get("version") == 2:
        return main2(camp, cfg)
    if cfg.get("version") == 4:
        return main4(camp, cfg)
    runs = [outcome(d) for d in sorted(glob.glob(os.path.join(HERE, "run", camp, f"{camp}-*"))) if os.path.exists(os.path.join(d, "run.json"))]
    cells = collections.defaultdict(list)
    for r in runs:
        cells[(r["arm"], r["fault"])].append(r)
    table = []
    for (arm, fault), rs in sorted(cells.items()):
        n = len(rs)
        table.append({
            "arm": arm, "fault": fault, "runs": n,
            "station_working": sum(1 for r in rs if r["station_working"]),
            "hw_reset": sum(1 for r in rs if r["hw_resets"] > 0),
            "cause_recorded": sum(1 for r in rs if r["cause_recorded"]),
            "cause_names_origin": sum(1 for r in rs if r["cause_names_origin"]),
            "meets_B_rule": sum(1 for r in rs if judge(fault, r)),
            "meets_B_rule_literal": sum(1 for r in rs if judge(fault, r, literal=True)),
            "incomplete": sum(1 for r in rs if r["station_working"] is None),
        })
    verdict = {}
    for row in table:
        if row["arm"] == "B":
            verdict[row["fault"]] = {"pass_runs": row["meets_B_rule"], "runs": row["runs"],
                                     "pass": row["runs"] > 0 and row["meets_B_rule"] >= 9 * row["runs"] / 10,
                                     "pass_runs_literal": row["meets_B_rule_literal"],
                                     "pass_literal": row["runs"] > 0 and row["meets_B_rule_literal"] >= 9 * row["runs"] / 10}
    false_resets = sum(r["hw_resets"] for r in runs if r["fault"] == "H")
    out = {
        "campaign": camp,
        "note": "Functional outcomes of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, icount); not QNX performance measurements.",
        "runs": len(runs), "table": table, "arm_B_verdict": verdict,
        "false_resets_in_healthy_runs": false_resets, "per_run": runs,
    }
    os.makedirs(os.path.join(HERE, "results"), exist_ok=True)
    json.dump(out, open(os.path.join(HERE, "results", f"{camp}.json"), "w"), indent=1)

    names = cfg["arms"]
    lines = [f"# {camp} results", "",
             "Generated by `experiments/campaign/summarize.py` from the run directories. Thresholds: "
             f"`scenarios/{camp}/thresholds.toml` (committed before the runs). Outcomes are functional behaviour of "
             "Kickgate on QNX 8.0 x86_64 in QEMU (TCG, `-icount`), measured independently of kickgated; they are not "
             "QNX performance measurements.", "",
             "| Arm | Fault | Runs | Station working at end | Hardware reset | Cause recorded | Cause names the fault's origin |",
             "|---|---|---|---|---|---|---|"]
    for row in table:
        lines.append(f"| {row['arm']} | {row['fault']} | {row['runs']} | {row['station_working']}/{row['runs']} | "
                     f"{row['hw_reset']}/{row['runs']} | {row['cause_recorded']}/{row['runs']} | {row['cause_names_origin']}/{row['runs']} |")
    lines += ["", f"False resets across all healthy (H) runs: **{false_resets}**", "", "Arm B against the pre-registered rules:", ""]
    for f, v in sorted(verdict.items()):
        lines.append(f"- {f}: {v['pass_runs']}/{v['runs']} as first scored — {'pass' if v['pass'] else 'FAIL'}; "
                     f"literal reading {v['pass_runs_literal']}/{v['runs']} — {'pass' if v['pass_literal'] else 'FAIL'}")
    notes = os.path.join(HERE, "scenarios", camp, "disclosures.md")
    if os.path.exists(notes):
        lines += ["", open(notes).read().strip()]
    lines += ["", "Arms:", ""] + [f"- **{k}**: {v}" for k, v in names.items()]
    lines += ["", "Faults:", ""] + [f"- **{k}**: {v}" for k, v in cfg["faults"].items()]
    open(os.path.join(HERE, "docs", f"results-{camp}.md"), "w").write("\n".join(lines) + "\n")
    print("\n".join(lines[4:4 + len(table) + 6]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
