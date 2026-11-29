#!/usr/bin/env python3
"""Original score and sound effects for the Kickgate video, synthesized from code (no
samples, no third-party audio), cued from the same timeline as the pictures.

    audio.py <timeline.json> <out_dir>   -> music.wav, sfx.wav (48 kHz stereo)
"""
import json
import os
import sys

import numpy as np
import soundfile as sf

SR = 48000
rng = np.random.default_rng(7)


def t_axis(sec):
    return np.arange(int(sec * SR)) / SR


def lowpass(x, cutoff):
    """one-pole lowpass applied twice; cutoff may be an array"""
    a = np.exp(-2 * np.pi * np.asarray(cutoff) / SR) * np.ones_like(x)
    y = np.empty_like(x)
    for _ in range(2):
        acc = 0.0
        for i in range(len(x)):
            acc = (1 - a[i]) * x[i] + a[i] * acc
            y[i] = acc
        x = y.copy()
    return y


def lowpass_fast(x, cutoff):
    """FFT brick-ish lowpass with a soft rolloff (static cutoff), for long signals"""
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    X *= 1 / np.sqrt(1 + (f / cutoff) ** 4)
    return np.fft.irfft(X, len(x))


def highpass_fast(x, cutoff):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    X *= (f / cutoff) ** 2 / np.sqrt(1 + (f / cutoff) ** 4)
    return np.fft.irfft(X, len(x))


def saw(freq, t):
    p = (freq * t) % 1.0
    return 2 * p - 1


def note_hz(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def reverb(x, seconds=2.4, mix=0.28):
    n = int(seconds * SR)
    out = np.zeros((len(x) + n, 2))
    for ch in range(2):
        ir = rng.standard_normal(n) * np.exp(-np.arange(n) / (SR * seconds / 6.5))
        ir = lowpass_fast(ir, 6000)
        ir /= np.sqrt(np.sum(ir ** 2))
        size = 1 << int(np.ceil(np.log2(len(x) + n)))
        wet = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[: len(x) + n]
        out[:, ch] = wet
    dry = np.zeros_like(out)
    dry[: len(x), 0] = x
    dry[: len(x), 1] = x
    return (1 - mix) * dry + mix * out


def place(buf, sig, at, gain=1.0, pan=0.0):
    i = int(at * SR)
    if i >= len(buf):
        return
    sig = sig[: len(buf) - i]
    if sig.ndim == 1:
        l, r = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
        buf[i:i + len(sig), 0] += sig * gain * l * 1.414
        buf[i:i + len(sig), 1] += sig * gain * r * 1.414
    else:
        buf[i:i + len(sig)] += sig * gain


# ------------------------------------------------------------------ score

BPM = 92
BEAT = 60 / BPM
BAR = 4 * BEAT
# A minor: Am, F, C, G; MIDI roots
PROG = [(57, [57, 60, 64]), (53, [53, 57, 60]), (48, [52, 55, 60]), (55, [55, 59, 62])]


def section_levels(tl):
    """per-scene intensity of each layer: pad, bass, arp, drums"""
    lv = {"intro": (0.8, 0.0, 0.0, 0.0), "hook": (0.9, 0.9, 0.7, 0.85), "title": (1.0, 0.6, 0.0, 0.0),
          "problem": (0.8, 0.5, 0.0, 0.0), "progress": (0.8, 0.7, 0.55, 0.35), "culprit": (0.8, 0.8, 0.7, 0.5),
          "reset": (0.75, 0.6, 0.0, 0.0), "real": (0.6, 0.4, 0.4, 0.0), "fleet": (0.8, 0.8, 0.6, 0.55),
          "qnx": (0.8, 0.7, 0.65, 0.35), "evidence": (0.9, 0.9, 0.8, 0.8), "close": (1.0, 0.7, 0.3, 0.0)}
    marks = [(0.0, lv["intro"])] + [(s["start"], lv[s["id"]]) for s in tl["scenes"]]
    return marks


def envelope_from_marks(marks, idx, total, fade=1.2):
    t = t_axis(total)
    env = np.zeros_like(t)
    for k, (start, levels) in enumerate(marks):
        end = marks[k + 1][0] if k + 1 < len(marks) else total
        m = (t >= start) & (t < end)
        env[m] = levels[idx]
    # smooth the steps
    w = int(fade * SR)
    kern = np.hanning(w)
    kern /= kern.sum()
    return np.convolve(env, kern, mode="same")


def score(tl):
    total = tl["total"] + 3.0
    t = t_axis(total)
    marks = section_levels(tl)
    pad = np.zeros_like(t)
    bass = np.zeros_like(t)
    arp = np.zeros_like(t)
    drums = np.zeros_like(t)
    nbars = int(total / BAR) + 1
    for b in range(nbars):
        root, triad = PROG[(b // 2) % 4]
        t0 = b * BAR
        seg = t_axis(BAR + 1.6)
        env = np.minimum(1, seg / 0.9) * np.where(seg > BAR, np.exp(-(seg - BAR) / 0.5), 1.0)
        # pad: three detuned saws per chord tone
        s = np.zeros_like(seg)
        for n in triad + [root + 12]:
            f = note_hz(n)
            for d in (-0.0042, 0, 0.0039):
                s += saw(f * (1 + d), seg + rng.random())
        s = lowpass_fast(s, 1400 + 500 * np.sin(b / 3)) / 10
        place_mono(pad, s * env, t0)
        # bass: a soft sine on the root with a little second harmonic
        f = note_hz(root - 24)
        benv = np.minimum(1, seg / 0.05) * np.exp(-seg / 2.4)
        bs = (np.sin(2 * np.pi * f * seg) + 0.25 * np.sin(4 * np.pi * f * seg)) * benv
        place_mono(bass, bs[: int(BAR * SR)] * 0.55, t0)
        # arp: eighth notes over the chord tones, two octaves up
        tones = [n + 12 for n in triad] + [triad[1] + 24]
        for e in range(8):
            n = tones[[0, 1, 2, 3, 2, 1, 2, 3][e]]
            pt = t_axis(0.5)
            pl = (np.sin(2 * np.pi * note_hz(n) * pt) + 0.3 * np.sin(6 * np.pi * note_hz(n) * pt)) * np.exp(-pt / 0.16)
            place_mono(arp, pl * 0.22, t0 + e * BEAT / 2)
        # drums: soft kick on 1 and 3, hats on eighths
        for q in (0, 2):
            kt = t_axis(0.35)
            kf = 45 + 75 * np.exp(-kt / 0.04)
            kick = np.sin(2 * np.pi * np.cumsum(kf) / SR) * np.exp(-kt / 0.12)
            place_mono(drums, kick * 0.9, t0 + q * BEAT)
        for e in range(8):
            ht = t_axis(0.05)
            hat = highpass_fast(rng.standard_normal(len(ht)), 7000) * np.exp(-ht / 0.012)
            place_mono(drums, hat * (0.10 if e % 2 else 0.06), t0 + e * BEAT / 2)
    # delay on the arp (dotted eighth), stereo-ish
    d = int(BEAT * 0.75 * SR)
    arp_d = arp.copy()
    arp_d[d:] += 0.35 * arp[:-d]
    arp_d[2 * d:] += 0.15 * arp[:-2 * d]
    layers = [pad, bass, arp_d, drums]
    mix = sum(layer * envelope_from_marks(marks, i, total) for i, layer in enumerate(layers))
    # global fades
    mix *= np.minimum(1, t / 2.0) * np.clip((total - t) / 3.0, 0, 1)
    st = reverb(mix, 2.6, 0.3)[: len(mix)]
    st = np.tanh(st * 1.4) / 1.4
    return st / (np.max(np.abs(st)) + 1e-9) * 0.7


def place_mono(buf, sig, at):
    i = int(at * SR)
    if i >= len(buf):
        return
    sig = sig[: len(buf) - i]
    buf[i:i + len(sig)] += sig


# ------------------------------------------------------------------ sound effects

def whoosh(sec=0.7, up=True):
    t = t_axis(sec)
    n = rng.standard_normal(len(t))
    env = np.sin(np.pi * t / sec) ** 2
    out = np.zeros_like(t)
    # sweep by blending bands
    for k, fc in enumerate((600, 1500, 3500, 7000)):
        band = lowpass_fast(n, fc) - lowpass_fast(n, fc / 2)
        w = np.clip((t / sec if up else 1 - t / sec) * 4 - k + 1, 0, 1)
        out += band * w
    return out * env * 0.6


def thud():
    t = t_axis(0.6)
    f = 40 + 90 * np.exp(-t / 0.05)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.18)


def glitch():
    t = t_axis(0.8)
    n = rng.standard_normal(len(t))
    crushed = np.round(n * 3) / 3
    gate = (np.sin(2 * np.pi * 23 * t) > 0).astype(float)
    th = np.pad(thud(), (0, max(0, len(t) - len(thud()))))[: len(t)]
    return crushed * gate * np.exp(-t / 0.25) * 0.5 + th * 1.2


def chime(notes=(76, 83), sec=1.4):
    t = t_axis(sec)
    out = np.zeros_like(t)
    for i, n in enumerate(notes):
        tt = t - i * 0.09
        m = tt > 0
        f = note_hz(n)
        out[m] += (np.sin(2 * np.pi * f * tt[m]) + 0.4 * np.sin(2 * np.pi * 2.76 * f * tt[m]) * np.exp(-tt[m] / 0.2)) * np.exp(-tt[m] / 0.45)
    return out * 0.35


def sweep(f0, f1, sec):
    t = t_axis(sec)
    f = f0 * (f1 / f0) ** (t / sec)
    trem = 0.7 + 0.3 * np.sin(2 * np.pi * 14 * t)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.sin(np.pi * t / sec) * trem * 0.25


def click():
    t = t_axis(0.03)
    return highpass_fast(rng.standard_normal(len(t)), 2500) * np.exp(-t / 0.004) * 0.35


def pop():
    t = t_axis(0.12)
    f = 900 - 400 * t / 0.12
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.03) * 0.4


def hit():
    t = t_axis(2.5)
    shimmer = sum(np.sin(2 * np.pi * note_hz(n) * t) * np.exp(-t / 0.9) for n in (69, 76, 81, 88)) * 0.12
    return shimmer + np.pad(thud(), (0, max(0, len(t) - len(thud()))))[: len(t)]


def sfx(tl):
    total = tl["total"] + 3.0
    buf = np.zeros((int(total * SR), 2))
    sc = {s["id"]: s for s in tl["scenes"]}
    cue = lambda i, k: sc[i]["start"] + sc[i]["sentences"][min(k, len(sc[i]["sentences"]) - 1)]["t"]
    # transitions
    for s in tl["scenes"][1:]:
        place(buf, whoosh(0.8, True), s["start"] - 0.45, 0.5, 0.0)
    place(buf, whoosh(1.4, True), 1.6, 0.45)
    # hook (mirrors scenes1.tsx timings)
    h0 = sc["hook"]["start"]
    job_in = cue("hook", 2) + 0.7
    place(buf, thud(), job_in + 0.05, 0.9)
    reset_at = cue("hook", 5) + 1.9
    place(buf, glitch(), reset_at, 0.8, -0.4)
    scan = cue("hook", 6) + 0.1
    place(buf, sweep(500, 1800, 0.9), scan, 0.6, 0.4)
    place(buf, sweep(900, 220, 1.0), cue("hook", 6) + 1.0, 0.5, 0.4)
    place(buf, chime(), cue("hook", 6) + 2.3, 0.8, 0.4)
    # title
    place(buf, hit(), sc["title"]["start"] + 0.1, 0.55)
    # problem: reboot glitch
    place(buf, glitch(), cue("problem", 3) + 2.0, 0.5)
    # progress: freeze
    place(buf, sweep(700, 300, 0.5), cue("progress", 2) + 0.3, 0.4)
    # culprit
    place(buf, sweep(400, 1600, 2.9), cue("culprit", 2) + 0.3, 0.35)
    place(buf, sweep(900, 220, 1.1), cue("culprit", 4) + 0.2, 0.5)
    place(buf, chime((79, 86)), cue("culprit", 4) + 1.4, 0.6)
    place(buf, sweep(250, 900, 0.5), cue("culprit", 5) + 0.3, 0.4)
    place(buf, thud(), cue("culprit", 5) + 1.4, 0.6)
    # reset scene
    r0 = cue("reset", 0)
    for k in range(10):
        place(buf, click(), r0 + 2.0 + k * 0.26, 0.6)
    place(buf, glitch(), r0 + 4.0, 0.9)
    for k, dt in enumerate((0.5, 1.2, 1.9)):
        place(buf, chime((64 + k * 2,), 0.7), cue("reset", 2) + dt, 0.5)
    place(buf, chime((69, 76, 81)), cue("reset", 2) + 2.0, 0.6)
    # real: key clicks on command lines
    for at in (2.4, cue("real", 1) - sc["real"]["start"], cue("real", 1) - sc["real"]["start"] + 2.2, cue("real", 2) - sc["real"]["start"]):
        for k in range(8):
            place(buf, click(), sc["real"]["start"] + at + k * 0.055, 0.5, 0.2)
    # fleet chat
    place(buf, pop(), cue("fleet", 1) + 0.1, 0.6, 0.5)
    place(buf, pop(), cue("fleet", 1) + 1.2, 0.5, 0.5)
    place(buf, pop(), cue("fleet", 1) + 1.9, 0.6, 0.5)
    # evidence counters
    for k in range(14):
        place(buf, click(), sc["evidence"]["start"] + 0.3 + k * 0.08, 0.35)
    place(buf, chime((76, 83, 88)), cue("evidence", 1) + 1.7, 0.6)
    # close
    place(buf, hit(), sc["close"]["start"] + 0.1, 0.7)
    buf = np.tanh(buf * 1.2) / 1.2
    return buf


def main():
    tl = json.load(open(sys.argv[1]))
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    sf.write(os.path.join(out, "music.wav"), score(tl), SR)
    sf.write(os.path.join(out, "sfx.wav"), sfx(tl), SR)
    print("music.wav, sfx.wav", round(tl["total"] + 3, 1), "s")


if __name__ == "__main__":
    main()
