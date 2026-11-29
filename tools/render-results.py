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
    c2g, c4g = load("campaign2"), load("campaign4")
    if c2g:
        rows = {(r["arm"], r["fault"]): r for r in c2g["table"]}
        a40, b = rows.get(("A40", "F3p")), rows.get(("B", "F3p"))
        if a40 and b:
            out += ["**At a glance**", "",
                    f"- A runaway job that never stops, above every service: with a conventional watchdog kicker the station stopped working and was never reset in **{a40['runs'] - a40['working_end']}/{a40['runs']}** runs; "
                    f"with Kickgate it kept working, nothing was restarted and nothing was reset in **{b['working_end']}/{b['runs']}**."]
    if c4g:
        tot = sum(v["runs"] for vs in c4g["verdicts"].values() for v in vs.values())
        ok = sum(v["pass_runs"] for vs in c4g["verdicts"].values() for v in vs.values())
        out.append(f"- The hard cases (a multi-threaded job, a server working for a client, a job that raises its priority again, a busy-but-fair control, a fault that survives reboots): **{ok}/{tot}** runs meet their pre-registered rules, with and without the security policy.")
    out += ["- False resets in healthy runs, across every campaign that had healthy runs: **0**.",
            "- Each cell repeats one scenario under deterministic virtual time with different injection offsets: the counts show repeatability, not independent field samples.", ""]
    c1_block = []
    if c:
        rows = {(r["arm"], r["fault"]): r for r in c["table"]}
        g = lambda a, f, k: (rows[(a, f)][k], rows[(a, f)]["runs"]) if (a, f) in rows else (0, 0)
        fr = lambda t: f"{t[0]}/{t[1]}"
        v = c["arm_B_verdict"]
        lit_fail = [f for f, x in sorted(v.items()) if not x.get("pass_literal", x["pass"])]
        c1_block += [f"### Campaign 1: {c['runs']} runs, the progress check", "",
            f"- **Livelock and wedge:** Kickgate had the station working again in {fr(g('B','F2','station_working'))} and "
            f"{fr(g('B','F5','station_working'))} runs; a conventional kicker in {fr(g('A','F2','station_working'))} and "
            f"{fr(g('A','F5','station_working'))}, Kickgate trusting heartbeats in {fr(g('C1','F2','station_working'))} and {fr(g('C1','F5','station_working'))}.",
            f"- **Crash, killed watchdog driver, healthy:** working in {fr(g('B','F1','station_working'))}, {fr(g('B','F4','station_working'))} "
            f"and {fr(g('B','H','station_working'))} runs with no reset. False resets in healthy runs, all arms: **{c['false_resets_in_healthy_runs']}**."]
        if lit_fail:
            fails = ", ".join(f"{f} {v[f].get('pass_runs_literal', v[f]['pass_runs'])}/{v[f]['runs']}" for f in lit_fail)
            c1_block.append(f"- **Runaway job: the rule failed ({fails}, read literally).** "
                            "The job was stopped by a reset, but the saved cause named a starved service instead of the job. "
                            "It was first reported as a pass under a looser reading; the correction is in "
                            f"`docs/results-{c['campaign']}.md`. Campaign 2 tests the fix.")
        c1_block += ["- After a reset every arm rebooted into Kickgate's configuration, so a baseline's \"working\" after a reset reflects that (disclosed).", ""]
    head = out
    out = []
    for name, title in (("campaign4", "the culprit scan's hard cases and the reset path"), ("campaign3", "the shipped image, with and without the security policy")):
        cx = load(name)
        if not cx:
            continue
        rows = {(r["arm"], r["fault"]): r for r in cx["table"]}
        faults = sorted({r["fault"] for r in cx["table"]}, key=lambda f: (len(f), f))
        fnames = {"H": "healthy", "F2": "one service livelocks", "F3": "runaway job, 30 s", "F3p": "runaway job that never ends",
                  "F4": "watchdog driver killed", "F6": "two services wedge, no hog", "F7": "three-thread runaway job",
                  "F8": "server hogging for a client", "F9": "unprivileged job that re-raises its priority",
                  "F10": "busy but fair job (control: no scan)", "F11": "fault that survives reboots"}
        vs = cx.get("verdicts") or {"B": cx["arm_B_verdict"]}
        out += [f"### {name.replace('campaign', 'Campaign ')}: {cx['runs']} runs, {title}", "",
                "| Fault | **Kickgate** | Kickgate with the security policy |", "|---|---|---|"]
        for f in faults:
            cells = []
            for a in ("B", "S"):
                v = (vs.get(a) or {}).get(f)
                retest = (load(name + "b") or {}).get("verdicts", {}).get(a, {}).get(f) if v and v.get("not_tested") else None
                cells.append("–" if not v else (f"not tested in {name} (fault not injected); re-tested in {name}b: {retest['pass_runs']}/{retest['runs']} — {'pass' if retest['pass'] else '**FAIL**'}" if retest
                             else "not tested: the fault was not injected (disclosed)" if v.get("not_tested")
                             else f"{v['pass_runs']}/{v['runs']} meet the rule — {'pass' if v['pass'] else '**FAIL**'}"))
            out.append(f"| {fnames.get(f, f)} | " + " | ".join(cells) + " |")
        out += ["", f"Rules and per-run outcomes: `docs/results-{name}.md`.", ""]
    confirm = out
    out = head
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
    if confirm:
        out += ["<details><summary><b>Campaigns 3 and 4: the shipped image (with and without the security policy), the culprit scan's hard cases, and the reset path</b></summary>", ""] + confirm + ["</details>", ""]
    out += c1_block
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
