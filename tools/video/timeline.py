#!/usr/bin/env python3
"""Build the video timeline from the narration clips' durations, and the data the
Remotion scenes show (captions, recorded QNX output, MCP answers).

    timeline.py <vo_dir> <qnx_dir> <live_dir>  -> remotion/src/timeline.json
"""
import json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FPS = 30
INTRO, GAP, OUTRO = 3.2, 0.8, 4.0


def main():
    vo, qnx, live = sys.argv[1:4]
    spec = json.load(open(os.path.join(HERE, "narration.json")))
    dur = json.load(open(os.path.join(vo, "durations.json")))
    t, scenes = INTRO, []
    for sc in spec["scenes"]:
        d = dur[sc["id"]]["duration"]
        span = d + GAP + (OUTRO if sc["id"] == "close" else 0)
        scenes.append({"id": sc["id"], "start": round(t, 3), "voice": d, "length": round(span, 3),
                       "from": round(t * FPS), "frames": round(span * FPS), "sentences": dur[sc["id"]]["sentences"]})
        t += span
    att = sorted(f for f in os.listdir(live) if f.startswith("mcp-att-"))
    need = json.loads(json.load(open(os.path.join(live, att[-1])))["result"]["content"][0]["text"])["needs_attention"] if att else []
    report = open(os.path.join(live, "report-river.md")).read() if os.path.exists(os.path.join(live, "report-river.md")) else ""
    follow = [l[2:] for l in report.split("## Suggested follow-up")[-1].splitlines() if l.startswith("- ")][:2]
    data = {
        "fps": FPS, "total": round(t, 3), "frames": round(t * FPS), "intro": INTRO, "scenes": scenes,
        "qnx": {"boot": open(os.path.join(qnx, "boot.txt")).read().strip().splitlines(),
                "before": open(os.path.join(qnx, "before.txt")).read().rstrip().splitlines(),
                "after": open(os.path.join(qnx, "after.txt")).read().rstrip().splitlines()},
        "mcp": {"attention": [{"station": s["station"], "state": s["state"], "headline": s["headline"]} for s in need],
                "follow": follow},
    }
    json.dump(data, open(os.path.join(HERE, "remotion", "src", "timeline.json"), "w"), indent=1)
    print(f"{len(scenes)} scenes, {t:.1f} s")


if __name__ == "__main__":
    main()
