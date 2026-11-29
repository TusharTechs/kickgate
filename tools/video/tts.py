"""Kokoro narration, one clip per scene, synthesized sentence by sentence so every
sentence's start time is known (captions and animation cues use them)."""
import json, re, sys
import numpy as np, soundfile as sf
from kokoro_onnx import Kokoro

DISPLAY = [("Q N X eight", "QNX 8.0"), ("Q N X", "QNX"), ("A I", "AI"), ("slash proc", "/proc"), ("sched set", "SchedSet"),
           ("priority twenty", "priority 20"), ("priority one", "priority 1"), ("Three hundred and forty", "340")]
spec = json.load(open(sys.argv[1]))
k = Kokoro("kokoro-v1.0.onnx", "voices-v1.0.bin")
PAUSE = 0.14
out = {}
for sc in spec["scenes"]:
    sents = [s for s in re.split(r"(?<=[.!?])\s+", sc["say"].strip()) if s]
    pieces, cues, t, sr = [], [], 0.0, 24000
    for s in sents:
        a, sr = k.create(s, voice=spec["voice"], speed=spec["speed"], lang="en-us")
        cap = s
        for x, y in DISPLAY:
            cap = cap.replace(x, y)
        cues.append({"t": round(t, 3), "d": round(len(a) / sr, 3), "text": cap})
        pieces += [a, np.zeros(int(PAUSE * sr), dtype=a.dtype)]
        t += len(a) / sr + PAUSE
    audio = np.concatenate(pieces[:-1])
    sf.write(f"vo/{sc['id']}.wav", audio, sr)
    out[sc["id"]] = {"duration": round(len(audio) / sr, 3), "sentences": cues}
    print(sc["id"], out[sc["id"]]["duration"], len(cues))
json.dump(out, open("vo/durations.json", "w"), indent=1)
print("total", round(sum(v["duration"] for v in out.values()), 1))
