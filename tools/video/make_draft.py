#!/usr/bin/env python3
"""Assemble a silent draft of the Kickgate video (1280x720, captions on cards) from real
recordings: the console's compare replay, live fleet captures, the operator MCP server's
answers, the architecture diagram, the security policy and the evidence view.

    make_draft.py --compare DIR --live DIR --out FILE.mp4

  --compare  frames f00.png..fNN.png of console/?kiosk=1#replay/1/F3p/compare/<n>
  --live     s0-NNN.png, s1-NNN.png, s2-NNN.png (console live view of stations 0..2),
             mcp-att-*.json (fleet_attention replies) and report-river.md (incident_report)
Needs Google Chrome (headless) and ffmpeg. Narration is added separately.
"""
import argparse
import glob
import json
import os
import subprocess
import tempfile
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"


def shot(url, out, w=1280, h=720, budget=2500, dark=True):
    args = [CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", f"--window-size={w},{h}",
            f"--virtual-time-budget={budget}", f"--screenshot={out}", url]
    if dark:
        args.insert(1, "--force-dark-mode")
    subprocess.run(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)


def card(tmp, name, **kw):
    out = os.path.join(tmp, name + ".png")
    shot("file://" + os.path.join(HERE, "card.html") + "?" + urllib.parse.urlencode(kw), out)
    return out


def code(tmp, name, title, sub, text):
    out = os.path.join(tmp, name + ".png")
    shot("file://" + os.path.join(HERE, "code.html") + "?" + urllib.parse.urlencode({"title": title, "sub": sub, "code": text}), out)
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--compare", required=True)
    ap.add_argument("--live", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="kg-video-")
    seq = []                                   # (png, seconds)

    seq.append((card(tmp, "c00", logo=1, title="Keeps an unattended QNX system working, not just alive.",
                     body="Finds the job starving your services and lowers it before restarting anything.|If it must reset the machine, the reason survives the reboot.", steps=1), 5))
    seq.append((card(tmp, "c01", tag="Recorded on QNX OS 8.0 (QEMU)", title="Same fault. Three supervisors.",
                     body="A runaway job starts at priority 20, above every service, and never stops."), 3.5))
    frames = sorted(glob.glob(os.path.join(a.compare, "f*.png")))
    for i, f in enumerate(frames):
        seq.append((f, 3.0 if i in (0, len(frames) - 1) else 1.6))
    seq.append((card(tmp, "c02", tag="The problem", title="Alive is not working.",
                     body="A watchdog kicker keeps kicking while its own thread runs, so a station that stopped working looks healthy.|And when the watchdog does fire, the reboot erases the reason."), 6))
    seq.append((card(tmp, "c03", tag="Live", title="Three QNX stations, three incidents.",
                     body="weather-mast-07: a runaway compression job.|river-gauge-12: a fault that survives reboots.|telecom-site-03: the watchdog driver is killed."), 5))
    for st, picks, dur in (("s0", range(0, 12), 1.3), ("s1", range(0, 33, 2), 1.1), ("s2", range(4, 16), 1.0)):
        for i in picks:
            f = os.path.join(a.live, f"{st}-{i:03d}.png")
            if os.path.exists(f):
                seq.append((f, dur))
    arch = os.path.join(tmp, "arch.png")
    shot("file://" + os.path.join(ROOT, "docs", "media", "architecture.svg"), arch, 1200, 640, dark=False)
    seq.append((card(tmp, "c04", tag="Why QNX", title="On QNX, priority is the diagnosis.",
                     body="Kickgate reads every thread through `/proc`, follows a busy server back to its client, and lowers the right process with `SchedSet`.|The watchdog driver is a restartable resource manager that adopts the running timer."), 6))
    seq.append((arch, 8))

    att = sorted(glob.glob(os.path.join(a.live, "mcp-att-*.json")))
    if att:
        reply = json.loads(open(att[-1]).read())["result"]["content"][0]["text"]
        need = json.loads(reply)["needs_attention"]
        text = "> Which stations need attention?\n\n" + "\n".join(f"{s['station']}  [{s['state']}]\n  {s['headline']}" for s in need)
        seq.append((code(tmp, "m01", "An operator asks an AI assistant", "kickgate_mcp.py · fleet_attention · read-only tools", text), 8))
    rp = os.path.join(a.live, "report-river.md")
    if os.path.exists(rp):
        r = open(rp).read()
        follow = r.split("## Suggested follow-up")[-1].split("_Generated")[0].strip()
        last = r.split("## Last reset decision")[-1].split("## Suggested")[0].strip()
        text = "> What happened at river-gauge-12, and what should I do?\n\n" + last + "\n\n" + follow
        seq.append((code(tmp, "m02", "incident_report", "the station decides; the AI explains", text), 10))

    pol = open(os.path.join(ROOT, "image", "secpol", "kickgate.secpol")).read()
    block = pol[pol.index("# === Rules for type kg_qwdtd_t"):pol.index("# === Rules for type kg_station_t")]
    seq.append((code(tmp, "p01", "Least privilege, recorded by secpolgenerate",
                     "the watchdog driver may touch only its own register page", block.strip()), 7))
    ev = os.path.join(tmp, "ev.png")
    shot("file://" + os.path.join(ROOT, "console", "index.html") + "#evidence", ev, 1280, 720, 3000)
    seq.append((card(tmp, "c05", tag="Evidence", title="Every claim is pre-registered.",
                     body="Five campaigns of runs on QNX 8.0, thresholds committed before each run.|Including the rule we failed first time, and the fix."), 5))
    seq.append((ev, 6))
    seq.append((card(tmp, "c06", logo=1, title="Kickgate",
                     body="Emulator only; no safety claims.|Code, evidence and console: open source (Apache-2.0)."), 5))

    lst = os.path.join(tmp, "list.txt")
    with open(lst, "w") as fh:
        for png, d in seq:
            fh.write(f"file '{png}'\nduration {d}\n")
        fh.write(f"file '{seq[-1][0]}'\n")
    vf = "scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2:color=0x0B1622,fps=30,format=yuv420p"
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst, "-vf", vf,
                    "-c:v", "libx264", "-crf", "20", "-movflags", "+faststart", a.out], check=True)
    total = sum(d for _, d in seq)
    print(f"{a.out}: {len(seq)} shots, {total:.0f} s")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
