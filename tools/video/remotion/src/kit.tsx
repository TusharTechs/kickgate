// Shared look and building blocks for the Kickgate video.
import React from "react";
import { AbsoluteFill, Easing, interpolate, spring, staticFile, useCurrentFrame, useVideoConfig } from "remotion";
import { loadFont } from "@remotion/fonts";
import timeline from "./timeline.json";

export const C = {
  ink: "#0B1622", ink2: "#0F1D2B", card: "#13212F", card2: "#182A3B", line: "#22364A", line2: "#2C445B",
  fg: "#ECEFF2", fg2: "#B7C3CE", muted: "#8597A8", teal: "#19B39A", tealSoft: "rgba(25,179,154,.16)",
  amber: "#F5A623", amberSoft: "rgba(245,166,35,.16)", red: "#FF6B5E", redSoft: "rgba(255,107,94,.18)", blue: "#7FB2FF",
};
export const FONT = "'Space Grotesk', ui-sans-serif, system-ui, sans-serif";
export const MONO = "ui-monospace, 'SF Mono', Menlo, monospace";

loadFont({ family: "Space Grotesk", url: staticFile("space-grotesk-latin-500-normal.woff2"), weight: "500" });
loadFont({ family: "Space Grotesk", url: staticFile("space-grotesk-latin-700-normal.woff2"), weight: "700" });

export type Scene = (typeof timeline.scenes)[number];
export const scene = (id: string): Scene => timeline.scenes.find((s) => s.id === id)!;
/** start (seconds, local to the scene) of sentence i of a scene */
export const cue = (id: string, i: number): number => scene(id).sentences[Math.min(i, scene(id).sentences.length - 1)].t;

/** local time in seconds inside the current Sequence */
export const useT = (): number => {
  const f = useCurrentFrame();
  const { fps } = useVideoConfig();
  return f / fps;
};
/** 0..1 between a and b (seconds), eased */
export const ramp = (t: number, a: number, b: number, ease = Easing.bezier(0.2, 0.7, 0.2, 1)) =>
  interpolate(t, [a, b], [0, 1], { extrapolateLeft: "clamp", extrapolateRight: "clamp", easing: ease });
export const useSpring = (atSeconds: number, damping = 14) => {
  const f = useCurrentFrame();
  const { fps } = useVideoConfig();
  return spring({ frame: f - atSeconds * fps, fps, config: { damping, mass: 0.8 } });
};

/** the moving backdrop shared by every scene */
export const Backdrop: React.FC = () => {
  const f = useCurrentFrame();
  const x = Math.sin(f / 180) * 120, y = Math.cos(f / 220) * 80;
  return (
    <AbsoluteFill style={{ background: C.ink, overflow: "hidden" }}>
      <AbsoluteFill style={{
        backgroundImage: `linear-gradient(${C.ink2} 1px, transparent 1px), linear-gradient(90deg, ${C.ink2} 1px, transparent 1px)`,
        backgroundSize: "80px 80px", backgroundPosition: `${(f * 0.25) % 80}px ${(f * 0.15) % 80}px`, opacity: 0.9,
      }} />
      <div style={{ position: "absolute", left: 300 + x, top: 120 + y, width: 900, height: 900, borderRadius: "50%",
        background: "radial-gradient(circle, rgba(25,179,154,.13), transparent 62%)" }} />
      <div style={{ position: "absolute", right: 120 - x, bottom: -200 - y, width: 1000, height: 1000, borderRadius: "50%",
        background: "radial-gradient(circle, rgba(245,166,35,.08), transparent 60%)" }} />
      <AbsoluteFill style={{ background: "radial-gradient(ellipse at center, transparent 55%, rgba(0,0,0,.55))" }} />
    </AbsoluteFill>
  );
};

/** the scene's label, top left */
export const Kicker: React.FC<{ text: string; color?: string }> = ({ text, color = C.teal }) => {
  const t = useT();
  const o = ramp(t, 0.1, 0.6);
  return (
    <div style={{ position: "absolute", left: 110, top: 78, opacity: o, transform: `translateX(${(1 - o) * -30}px)`,
      font: `700 22px ${FONT}`, letterSpacing: ".2em", textTransform: "uppercase", color, display: "flex", alignItems: "center", gap: 14 }}>
      <span style={{ width: 34, height: 3, background: color, borderRadius: 2 }} />{text}
    </div>
  );
};

/** captions: the sentence being spoken */
export const Captions: React.FC<{ id: string }> = ({ id }) => {
  const t = useT();
  const s = scene(id).sentences;
  let i = -1;
  for (let k = 0; k < s.length; k++) if (t >= s[k].t - 0.05) i = k;
  if (i < 0) return null;
  const cur = s[i];
  const end = cur.t + cur.d + 0.25;
  const o = Math.min(ramp(t, cur.t - 0.05, cur.t + 0.2), 1 - ramp(t, end, end + 0.25));
  return (
    <div style={{ position: "absolute", left: 0, right: 0, bottom: 58, display: "flex", justifyContent: "center", opacity: o }}>
      <div style={{ maxWidth: 1500, padding: "14px 30px", borderRadius: 16, background: "rgba(8,16,24,.72)", backdropFilter: "blur(8px)",
        border: `1px solid ${C.line}`, color: C.fg, font: `500 36px/1.35 ${FONT}`, textAlign: "center" }}>{cur.text}</div>
    </div>
  );
};

/* ---------------------------------------------------------------- priority ladder */
export const SLOTS = [50, 40, 25, 20, 12, 11, 10, 5, 1];
export type ChipState = "ok" | "stalled" | "restarting" | "down" | "hot" | "lowered" | "paused" | "plain" | "sup";
export type Ent = { id: string; label: string; prio: number; state: ChipState; note?: string; x?: number };

const chipStyle = (s: ChipState): React.CSSProperties => {
  switch (s) {
    case "ok": return { borderColor: C.teal, background: "rgba(25,179,154,.10)" };
    case "stalled": return { borderColor: C.amber, background: C.amberSoft };
    case "restarting": return { borderColor: C.blue, borderStyle: "dashed", background: "rgba(127,178,255,.10)" };
    case "down": return { borderColor: C.line2, background: C.card, opacity: 0.45 };
    case "hot": return { borderColor: C.red, background: C.redSoft, boxShadow: `0 0 26px ${C.redSoft}` };
    case "lowered": return { borderColor: C.line2, background: C.card, color: C.muted };
    case "paused": return { borderColor: C.line2, background: C.card, color: C.muted };
    case "sup": return { borderColor: C.teal, background: C.card };
    default: return { borderColor: C.line2, background: C.card };
  }
};

export const Chip: React.FC<{ e: Ent; y: number; scale?: number }> = ({ e, y, scale = 1 }) => {
  const f = useCurrentFrame();
  const flow = e.state === "ok" ? `repeating-linear-gradient(90deg, ${C.teal} 0 9px, transparent 9px 15px)`
    : e.state === "stalled" ? `repeating-linear-gradient(90deg, ${C.amber} 0 4px, transparent 4px 8px)`
    : e.state === "restarting" ? `linear-gradient(90deg, transparent, ${C.blue}, transparent)` : "none";
  return (
    <div style={{ position: "absolute", left: e.x ?? 70, top: y, height: 50 * scale, display: "flex", alignItems: "center", gap: 12 * scale,
      padding: `0 ${18 * scale}px`, borderRadius: 12 * scale, border: `2px solid ${C.line2}`, color: C.fg,
      font: `${e.state === "hot" ? 700 : 500} ${24 * scale}px ${FONT}`, whiteSpace: "nowrap", ...chipStyle(e.state) }}>
      <span>{e.label}</span>
      {e.note ? <span style={{ font: `500 ${17 * scale}px ${FONT}`, color: C.muted }}>{e.note}</span> : null}
      {flow !== "none" ? <span style={{ width: 46 * scale, height: 9 * scale, borderRadius: 5, background: flow,
        backgroundSize: e.state === "restarting" ? "200% 100%" : "30px 9px",
        backgroundPosition: e.state === "ok" ? `${(f * 1.4) % 30}px 0` : e.state === "restarting" ? `${100 - ((f * 4) % 200)}% 0` : "0 0" }} /> : null}
    </div>
  );
};

/** a vertical priority ladder; entity priority can be fractional while moving */
export const Ladder: React.FC<{ ents: Ent[]; width: number; height: number; band?: [number, number] | null; scale?: number;
  slots?: number[]; scanY?: number | null }> = ({ ents, width, height, band, scale = 1, slots = SLOTS, scanY }) => {
  const top = 54 * scale, row = (height - top - 40 * scale) / slots.length;
  const yOfSlot = (i: number) => top + i * row + (row - 50 * scale) / 2;
  const yOf = (p: number) => {
    // interpolate between slots for a moving priority
    for (let i = 0; i < slots.length - 1; i++) {
      if (p <= slots[i] && p >= slots[i + 1]) {
        const k = (slots[i] - p) / (slots[i] - slots[i + 1]);
        return yOfSlot(i) + k * (yOfSlot(i + 1) - yOfSlot(i));
      }
    }
    return p > slots[0] ? yOfSlot(0) : yOfSlot(slots.length - 1);
  };
  return (
    <div style={{ position: "relative", width, height, borderRadius: 18 * scale, background: "rgba(15,29,43,.85)", border: `1.5px solid ${C.line}`, overflow: "hidden" }}>
      <div style={{ position: "absolute", left: 16 * scale, top: 16 * scale, font: `700 ${15 * scale}px ${FONT}`, letterSpacing: ".16em", color: C.muted }}>RUNS FIRST</div>
      <div style={{ position: "absolute", left: 16 * scale, bottom: 12 * scale, font: `700 ${15 * scale}px ${FONT}`, letterSpacing: ".16em", color: C.muted }}>RUNS LAST</div>
      <div style={{ position: "absolute", left: 58 * scale, top: 44 * scale, bottom: 36 * scale, width: 2, background: C.line }} />
      {band ? (
        <div style={{ position: "absolute", left: 60 * scale, right: 0, top: yOf(band[0]) + 25 * scale, height: Math.max(0, yOf(band[1]) - yOf(band[0])),
          background: `linear-gradient(${C.redSoft}, transparent)`, borderTop: `2px dashed ${C.red}` }} />
      ) : null}
      {slots.map((p, i) => ents.some((e) => Math.abs(e.prio - p) < 0.5) ? (
        <div key={p} style={{ position: "absolute", left: 0, width: 50 * scale, textAlign: "right", top: yOfSlot(i) + 13 * scale,
          font: `700 ${20 * scale}px ${MONO}`, color: C.muted }}>{p}</div>
      ) : null)}
      {scanY != null ? (
        <div style={{ position: "absolute", left: 60 * scale, right: 0, top: top + scanY * (height - top - 40 * scale), height: 4,
          background: `linear-gradient(90deg, transparent, ${C.teal}, transparent)`, boxShadow: `0 0 30px ${C.teal}` }} />
      ) : null}
      {ents.map((e) => <Chip key={e.id} e={{ ...e, x: (e.x ?? 70) * scale }} y={yOf(e.prio)} scale={scale} />)}
    </div>
  );
};

/** a rounded badge */
export const Badge: React.FC<{ text: string; color: string; o?: number; size?: number }> = ({ text, color, o = 1, size = 22 }) => (
  <div style={{ display: "inline-flex", alignItems: "center", gap: 10, padding: "8px 18px", borderRadius: 999, border: `2px solid ${color}`,
    color, background: "rgba(8,16,24,.7)", font: `700 ${size}px ${FONT}`, letterSpacing: ".06em", textTransform: "uppercase", opacity: o,
    transform: `scale(${0.85 + 0.15 * o})` }}>{text}</div>
);

/** a white flash for a hardware reset */
export const Flash: React.FC<{ t: number; at: number }> = ({ t, at }) => {
  const o = t < at ? 0 : Math.max(0, 1 - (t - at) / 0.6);
  return <AbsoluteFill style={{ background: "#fff", opacity: o * 0.85, pointerEvents: "none" }} />;
};
