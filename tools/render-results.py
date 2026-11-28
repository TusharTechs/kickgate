#!/usr/bin/env python3
"""Rewrite the README results section from results/*.json (no hand-typed numbers).

    render-results.py      -> replaces the text between the results markers in README.md
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
START, END = "<!-- results:start -->", "<!-- results:end -->"
ARM = {"A": "Conventional kicker", "B": "**Kickgate**", "C1": "Kickgate, progress check off", "C2": "Kickgate below service priority"}
FAULT = {"H": "healthy", "F1": "crash", "F2": "livelock", "F3": "runaway high-priority job", "F4": "watchdog driver killed", "F5": "wedge"}


def load(name):
    p = os.path.join(HERE, "results", f"{name}.json")
    return json.load(open(p)) if os.path.exists(p) else None


def main() -> int:
    c = load("campaign1")
    o = load("oracle1")
    lr = load("oracle1-linux-reference")
    out = [START, "", "## Results",
           "",
           "Functional outcomes of Kickgate on QNX OS 8.0 x86_64 in QEMU (TCG with `-icount`). Thresholds were committed "
           "before every run (`scenarios/`). These are not QNX performance measurements and nothing is compared with any "
           "other operating system. Full tables: `docs/results-*.md`; every run can be replayed in the Kickgate Console (`console/open.sh`).", ""]
    if c:
        rows = {(r["arm"], r["fault"]): r for r in c["table"]}
        out += [f"### Campaign 1: {c['runs']} runs, one fault injected into a live station per run", "",
                "| Fault | " + " | ".join(ARM[a] for a in ("A", "B", "C1", "C2")) + " |",
                "|---|---|---|---|---|"]
        for f in ("H", "F1", "F2", "F3", "F4", "F5"):
            cells = []
            for a in ("A", "B", "C1", "C2"):
                r = rows.get((a, f))
                if not r:
                    cells.append("–")
                    continue
                txt = f"working {r['station_working']}/{r['runs']}"
                if r["hw_reset"]:
                    txt += f"; reset {r['hw_reset']}/{r['runs']}, cause {r['cause_recorded']}/{r['runs']}"
                cells.append(txt)
            out.append(f"| {FAULT[f]} | " + " | ".join(cells) + " |")
        v = c["arm_B_verdict"]
        lit_fail = [f for f, x in sorted(v.items()) if not x.get("pass_literal", x["pass"])]
        out += ["", f"False resets in healthy runs, all arms: **{c['false_resets_in_healthy_runs']}**. "
                "Kickgate against its pre-registered rules, read literally: " +
                ", ".join(f"{f} {x.get('pass_runs_literal', x['pass_runs'])}/{x['runs']}" for f, x in sorted(v.items())) + "."]
        if lit_fail:
            out.append(f"**{', '.join(lit_fail)} fails:** the runaway job is stopped by a reset, but the recorded cause names a "
                       "starved service instead of the job that held the CPU. It was first reported as a pass under a looser "
                       f"reading; see the corrections in `docs/results-{c['campaign']}.md`. "
                       "Campaign 2 tests the fix: a culprit scan that names and demotes the job before anything is restarted.")
        out.append("After a hardware reset every arm rebooted into Kickgate's configuration, so the conventional kicker's "
                   "\"working\" after a reset reflects that (campaign-1 disclosure).")
        out.append("")
    c2 = load("campaign2")
    if c2:
        rows = {(r["arm"], r["fault"]): r for r in c2["table"]}
        arms2 = (("A40", "Conventional kicker at Kickgate's priority"), ("B", "**Kickgate**"), ("B0", "Kickgate, culprit scan off"))
        out += [f"### Campaign 2: {c2['runs']} runs — a CPU hog above the services, and controls", "",
                "| Fault | " + " | ".join(n for _, n in arms2) + " |", "|---|---|---|---|"]
        for f, name in (("H", "healthy"), ("F2", "one service livelocks"), ("F3", "runaway job, 30 s"),
                        ("F3p", "runaway job that never ends"), ("F6", "two services wedge, no hog")):
            cells = []
            for a, _ in arms2:
                r = rows.get((a, f))
                if not r:
                    cells.append("–")
                    continue
                n = r["runs"]
                parts = []
                if f in ("F3", "F3p"):
                    parts.append(f"working during {r['working_during']}/{n}")
                parts.append(f"at end {r['working_end']}/{n}" if f in ("F3", "F3p") else f"working {r['working_end']}/{n}")
                parts.append(f"reset {r['hw_reset']}/{n}")
                if r["demoted_culprit"]:
                    parts.append(f"hog named and demoted {r['demoted_culprit']}/{n}")
                cells.append("; ".join(parts))
            out.append(f"| {name} | " + " | ".join(cells) + " |")
        v = c2["arm_B_verdict"]
        out += ["", f"False resets in healthy runs, all arms: **{c2['false_resets_in_healthy_runs']}**. "
                "Kickgate against its pre-registered rules: " +
                ", ".join(f"{f} {x['pass_runs']}/{x['runs']} {'pass' if x['pass'] else 'FAIL'}" for f, x in sorted(v.items())) + "."]
        out.append("")
    if o:
        out += ["### Driver oracle", "",
                f"The clean-room i6300esb driver is accepted in **{o['reference_accepted']}/{o['reference_runs']}** runs; "
                f"**{o['mutants_rejected']}/{len(o['mutants'])}** frozen broken drivers are rejected "
                "(judged only from QEMU's trace and watchdog events)."]
        if lr is not None:
            out.append(f"Linux's in-tree driver on the same emulated device is {'accepted' if lr.get('accepted') else 'rejected'} "
                       "under the same spec: a calibration point from a driver we did not write (the spec was corrected once after Linux's driver was first rejected; see `docs/results-oracle1.md`).")
        beh = sum(1 for m in o["mutants"] if any(r.startswith("B") for r in m["rules"]))
        pro = sum(1 for m in o["mutants"] if any(r.startswith("P") for r in m["rules"]))
        out.append(f"Behaviour checks alone catch {beh}/{len(o['mutants'])} of the broken drivers and protocol checks alone "
                   f"{pro}/{len(o['mutants'])}; the combination is needed to catch all of them. Several bugs (for example "
                   "setting the sticky lock bit, or erasing the previous-reset flag on every kick) behave correctly in a "
                   "watchdog test and are visible only in the register protocol.")
        surv = [m for m in o["mutants"] if not m["rejected"]]
        if surv:
            out.append("Not caught: " + "; ".join(f"{m['id']} ({m['bug']})" for m in surv) + ".")
        out.append("")
    out.append(END)
    readme = open(os.path.join(HERE, "README.md")).read()
    block = "\n".join(out)
    if START in readme:
        pre, rest = readme.split(START, 1)
        post = rest.split(END, 1)[1]
        readme = pre + block + post
    else:
        readme = readme.replace("## Components", block + "\n\n## Components", 1)
    open(os.path.join(HERE, "README.md"), "w").write(readme)
    print("README results section updated")
    return 0


if __name__ == "__main__":
    sys.exit(main())
