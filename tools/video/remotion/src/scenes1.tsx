// Intro, hook, title, problem, progress.
import React from "react";
import { AbsoluteFill, Img, interpolate, staticFile, useCurrentFrame } from "remotion";
import { Badge, C, cue, Ent, Flash, FONT, Kicker, Ladder, MONO, ramp, useSpring, useT } from "./kit";

/* ------------------------------------------------------------------ the mark */
export const Mark: React.FC<{ size: number; draw?: number }> = ({ size, draw = 1 }) => {
  const steps = 60 * draw;
  return (
    <svg width={size} height={size} viewBox="0 0 64 64">
      <rect width="64" height="64" rx="15" fill="#13212E" />
      <rect x="15" y="13" width="7.5" height="38" rx="3.75" fill="#F6F4EE" />
      <path d="M26.5 35 L46 50.5" stroke="#F6F4EE" strokeWidth="7.5" strokeLinecap="round" fill="none"
        strokeDasharray="30" strokeDashoffset={30 - 30 * Math.min(1, draw * 1.4)} />
      <path d="M26.5 32 H32 V25.5 H38.5 V19 H42.5" stroke="#19B39A" strokeWidth="5.5" strokeLinecap="round" strokeLinejoin="round" fill="none"
        strokeDasharray="60" strokeDashoffset={60 - steps} />
      <circle cx="48.5" cy="17" r={5 * Math.max(0, Math.min(1, (draw - 0.8) * 5))} fill="#F5A623" />
    </svg>
  );
};

export const Intro: React.FC = () => {
  const t = useT();
  const d = ramp(t, 0.2, 1.6);
  const o = 1 - ramp(t, 2.6, 3.2);
  return (
    <AbsoluteFill style={{ alignItems: "center", justifyContent: "center", opacity: o }}>
      <Mark size={190} draw={d} />
      <div style={{ marginTop: 34, font: `500 26px ${FONT}`, letterSpacing: ".3em", color: C.muted, opacity: ramp(t, 1.2, 1.9) }}>
        RECORDED ON QNX OS 8.0
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ hook: three supervisors */
const LANES = [
  { title: "Conventional kicker", sup: "hbkick", note: "kicks while alive" },
  { title: "Restart, then reset", sup: "kickgated", note: "no culprit scan" },
  { title: "Kickgate", sup: "kickgated", note: "supervisor" },
];

export const Hook: React.FC = () => {
  const t = useT();
  const f = useCurrentFrame();
  const jobIn = cue("hook", 2) + 0.7, stall = jobIn + 1.0;
  const focusA = cue("hook", 3), focusB = cue("hook", 5), resetAt = focusB + 1.9, focusC = cue("hook", 6);
  const scanA = focusC + 0.1, scanB = focusC + 1.0, lowerA = focusC + 1.0, lowerB = focusC + 2.0, okAt = focusC + 2.3;
  const jobDrop = useSpring(jobIn, 12);
  const focus = (i: number) => {
    if (t < focusA) return 1;
    const which = t < focusB ? 0 : t < focusC ? 1 : 2;
    const fin = ramp(t, 18.6, 19.4);
    return i === which ? 1 : 0.4 + 0.6 * fin;
  };
  return (
    <AbsoluteFill>
      <Kicker text="Same fault · three supervisors" />
      <div style={{ position: "absolute", left: 110, right: 110, top: 150, display: "flex", gap: 40 }}>
        {LANES.map((L, i) => {
          const restarting = i === 1 && t >= focusB + 0.2 && t < resetAt;
          const rebooted = i === 1 && t >= resetAt;
          const lowered = i === 2 && t >= lowerA;
          const lowerK = i === 2 ? ramp(t, lowerA, lowerB) : 0;
          const jobPrio = 20 - 19 * lowerK;
          const svcState = t < stall ? "ok" : rebooted ? (t < resetAt + 2.2 ? "down" : "ok") : restarting ? "restarting"
            : i === 2 && t >= okAt ? "ok" : "stalled";
          const ents: Ent[] = [
            { id: "q", label: "qwdtd", prio: 50, state: "plain" },
            { id: "s", label: L.sup, prio: 40, state: "sup", note: L.note },
            ...(t >= jobIn && !(rebooted) ? [{ id: "j", label: lowered ? "runaway job" : "runaway job", prio: i === 2 ? jobPrio : 20,
              state: (lowered ? "lowered" : "hot") as Ent["state"], note: lowered && lowerK > 0.95 ? "lowered" : undefined }] : []),
            { id: "a", label: "sampler", prio: 12, state: svcState as Ent["state"] },
            { id: "b", label: "uplink", prio: 11, state: svcState as Ent["state"] },
            { id: "c", label: "writer", prio: 10, state: svcState as Ent["state"] },
          ];
          const dropY = t >= jobIn ? (1 - jobDrop) * -260 : 0;
          const kickPulse = (i === 0 || (i === 2) || (i === 1 && t < resetAt)) ? (Math.sin(f / 4.5) + 1) / 2 : 0;
          const verdict = t < 18.6 ? null
            : i === 0 ? { text: "still kicked · station dead", color: C.red }
            : i === 1 ? { text: "hardware reset", color: C.amber }
            : { text: "working · nothing restarted", color: C.teal };
          return (
            <div key={i} style={{ flex: 1, opacity: focus(i), transform: `scale(${0.96 + 0.04 * focus(i)})`, transition: "none" }}>
              <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center", marginBottom: 16 }}>
                <div style={{ font: `700 32px ${FONT}`, color: i === 2 ? C.teal : C.fg }}>{L.title}</div>
                <div style={{ display: "flex", alignItems: "center", gap: 10, font: `700 18px ${FONT}`, letterSpacing: ".08em",
                  color: rebooted ? C.muted : C.amber }}>
                  <span style={{ width: 16, height: 16, borderRadius: "50%", background: rebooted ? C.line2 : C.amber,
                    boxShadow: `0 0 ${18 * kickPulse}px ${C.amber}` }} />{rebooted && t < resetAt + 2.2 ? "REBOOTING" : "KICKED"}
                </div>
              </div>
              <div style={{ position: "relative", transform: `translateY(${0}px)` }}>
                <Ladder width={540} height={560}
                  ents={ents.map((e) => (e.id === "j" ? { ...e, x: 70 } : e)).map((e) => e)}
                  band={t >= jobIn && !rebooted && !(i === 2 && lowerK > 0.5) ? [20, 12] : null}
                  slots={[50, 40, 20, 12, 11, 10, 1]}
                  scanY={i === 2 && t >= scanA && t < scanB ? ramp(t, scanA, scanB) : null} />
                {t >= jobIn && t < jobIn + 1 ? <div style={{ position: "absolute", left: 70, top: 220 + dropY, opacity: 0 }} /> : null}
                {i === 1 ? <Flash t={t} at={resetAt} /> : null}
              </div>
              <div style={{ height: 70, marginTop: 18, display: "flex", justifyContent: "center" }}>
                {verdict ? <Badge text={verdict.text} color={verdict.color} o={ramp(t, 18.6, 19.2)} /> : null}
                {i === 1 && t >= resetAt && t < resetAt + 1.6 ? <Badge text="hardware reset" color={C.red} o={1 - ramp(t, resetAt + 1.2, resetAt + 1.6)} /> : null}
                {i === 2 && t >= okAt && t < 18.6 ? <Badge text="no restart · no reset" color={C.teal} o={ramp(t, okAt, okAt + 0.4)} /> : null}
                {i === 0 && t >= focusA + 0.4 && t < focusB ? <Badge text="watchdog still kicked" color={C.red} o={ramp(t, focusA + 0.4, focusA + 0.8)} /> : null}
              </div>
            </div>
          );
        })}
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ title */
export const Title: React.FC = () => {
  const t = useT();
  const s = useSpring(0.1, 13);
  const w = useSpring(0.6, 15);
  const strike = ramp(t, cue("title", 2) + 0.3, cue("title", 2) + 0.9);
  return (
    <AbsoluteFill style={{ alignItems: "center", justifyContent: "center" }}>
      <div style={{ display: "flex", alignItems: "center", gap: 40, transform: `scale(${0.8 + 0.2 * s})`, opacity: s }}>
        <Mark size={170} draw={ramp(t, 0, 1)} />
        <div style={{ font: `700 150px ${FONT}`, letterSpacing: "-.03em", color: C.fg, transform: `translateX(${(1 - w) * 40}px)`, opacity: w }}>Kickgate</div>
      </div>
      <div style={{ marginTop: 40, font: `500 52px ${FONT}`, color: C.fg2, opacity: ramp(t, cue("title", 1), cue("title", 1) + 0.5) }}>
        Keeps unattended QNX systems <span style={{ color: C.teal, fontWeight: 700 }}>working</span>.{" "}
        <span style={{ position: "relative", opacity: ramp(t, cue("title", 2), cue("title", 2) + 0.4) }}>
          Not just alive.
          <span style={{ position: "absolute", left: 0, top: "52%", height: 4, width: `${strike * 100}%`, background: C.amber, borderRadius: 2 }} />
        </span>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ problem */
const Icon: React.FC<{ kind: "rail" | "grid" | "mast"; o: number }> = ({ kind, o }) => (
  <svg width="150" height="150" viewBox="0 0 64 64" style={{ opacity: o, transform: `translateY(${(1 - o) * 30}px)` }}>
    <g fill="none" stroke={C.fg2} strokeWidth="2.2" strokeLinecap="round" strokeLinejoin="round">
      {kind === "rail" ? (<><rect x="24" y="6" width="16" height="26" rx="4" /><circle cx="32" cy="13" r="3" stroke={C.red} /><circle cx="32" cy="24" r="3" stroke={C.teal} /><path d="M32 32v20M20 58l6-6h12l6 6M14 52h36" /></>)
        : kind === "grid" ? (<><path d="M32 6l-12 52M32 6l12 52M22 22h20M18 38h28M14 54h36M24 30l16 8M40 30l-16 8" /><path d="M8 18h8M48 18h8" stroke={C.amber} /></>)
        : (<><path d="M32 22v36M24 58l8-20 8 20M20 46h24" /><path d="M24 14a11 11 0 0 1 16 0M19 9a18 18 0 0 1 26 0" stroke={C.teal} /><circle cx="32" cy="20" r="3" /></>)}
    </g>
  </svg>
);

export const Problem: React.FC = () => {
  const t = useT();
  const f = useCurrentFrame();
  const c1 = cue("problem", 1), c2 = cue("problem", 2), c3 = cue("problem", 3);
  const sceneA = 1 - ramp(t, c2 - 0.4, c2);
  const ecg = (x: number) => {
    const p = ((x + f * 6) % 300) / 300;
    return p > 0.42 && p < 0.47 ? -60 : p > 0.47 && p < 0.52 ? 40 : 0;
  };
  const path = Array.from({ length: 120 }, (_, i) => `${i === 0 ? "M" : "L"}${i * 5} ${80 + ecg(i * 5)}`).join(" ");
  const erase = ramp(t, c3 + 1.0, c3 + 2.2);
  return (
    <AbsoluteFill>
      <Kicker text="The problem" color={C.amber} />
      <AbsoluteFill style={{ alignItems: "center", justifyContent: "center", opacity: sceneA }}>
        <div style={{ display: "flex", gap: 120 }}>
          {(["rail", "grid", "mast"] as const).map((k, i) => (
            <div key={k} style={{ textAlign: "center" }}>
              <Icon kind={k} o={ramp(t, 0.3 + i * 0.6, 0.9 + i * 0.6)} />
              <div style={{ font: `500 28px ${FONT}`, color: C.fg2, marginTop: 14, opacity: ramp(t, 0.5 + i * 0.6, 1.1 + i * 0.6) }}>
                {["Rail wayside", "Substation gateway", "Remote station"][i]}
              </div>
            </div>
          ))}
        </div>
        <div style={{ marginTop: 70, font: `700 64px ${FONT}`, color: C.fg, opacity: ramp(t, c1, c1 + 0.5) }}>
          Months. <span style={{ color: C.amber }}>Nobody on site.</span>
        </div>
      </AbsoluteFill>
      <AbsoluteFill style={{ alignItems: "center", justifyContent: "center", opacity: ramp(t, c2, c2 + 0.5) }}>
        <div style={{ display: "flex", gap: 70 }}>
          <div style={{ width: 760, padding: 40, borderRadius: 26, background: C.card, border: `1.5px solid ${C.line}` }}>
            <div style={{ font: `700 26px ${FONT}`, color: C.muted, letterSpacing: ".14em" }}>1 · ALIVE IS NOT WORKING</div>
            <svg width="600" height="160" style={{ marginTop: 20 }}><path d={path} stroke={C.teal} strokeWidth="4" fill="none" /></svg>
            <div style={{ display: "flex", justifyContent: "space-between", font: `700 34px ${FONT}` }}>
              <span style={{ color: C.teal }}>heartbeat ✓</span><span style={{ color: C.red }}>work: 0 / s</span>
            </div>
          </div>
          <div style={{ width: 760, padding: 40, borderRadius: 26, background: C.card, border: `1.5px solid ${C.line}`, opacity: ramp(t, c3, c3 + 0.5) }}>
            <div style={{ font: `700 26px ${FONT}`, color: C.muted, letterSpacing: ".14em" }}>2 · THE RESET ERASES THE REASON</div>
            <div style={{ marginTop: 24, font: `500 26px/1.7 ${MONO}`, color: C.fg2, position: "relative" }}>
              {["uplink: no frames sent", "sampler: queue full", "cpu: ???", "watchdog: expired"].map((l, i) => (
                <div key={i} style={{ opacity: 1 - ramp(t, c3 + 1.0 + i * 0.25, c3 + 1.4 + i * 0.25) }}>{l}</div>
              ))}
              <div style={{ position: "absolute", left: 0, top: 0, bottom: 0, width: `${erase * 100}%`, background: `linear-gradient(90deg, ${C.card} 85%, transparent)` }} />
              <div style={{ position: "absolute", left: 0, top: 70, font: `700 64px ${FONT}`, color: C.red, opacity: ramp(t, c3 + 2.0, c3 + 2.5) }}>REBOOT · why?</div>
            </div>
          </div>
        </div>
      </AbsoluteFill>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ progress */
export const Progress: React.FC = () => {
  const t = useT();
  const f = useCurrentFrame();
  const c1 = cue("progress", 1), c2 = cue("progress", 2);
  const freezeAt = c2 + 0.3;
  const svc = [
    { n: "sampler", rate: 18 }, { n: "uplink", rate: 4 }, { n: "writer", rate: 9 },
  ];
  const allMoving = t < freezeAt;
  const kick = allMoving ? (Math.sin(f / 4) + 1) / 2 : 0;
  const rung = t < freezeAt + 1.2 ? 0 : t < freezeAt + 3.2 ? 1 : 2;
  return (
    <AbsoluteFill>
      <Kicker text="Proof of progress" />
      <div style={{ position: "absolute", left: 160, top: 210, display: "flex", gap: 46 }}>
        {svc.map((s, i) => {
          const frozen = s.n === "uplink" && t >= freezeAt;
          const value = Math.floor((frozen ? freezeAt : t) * s.rate * 7 + 1200 * (i + 1));
          const o = ramp(t, 0.2 + i * 0.25, 0.7 + i * 0.25);
          return (
            <div key={s.n} style={{ width: 400, padding: "30px 34px", borderRadius: 24, background: C.card, opacity: o,
              border: `2px solid ${frozen ? C.amber : C.teal}`, boxShadow: frozen ? `0 0 40px ${C.amberSoft}` : "none" }}>
              <div style={{ font: `700 30px ${FONT}`, color: C.fg }}>{s.n}</div>
              <div style={{ font: `700 76px ${MONO}`, color: frozen ? C.amber : C.teal, marginTop: 10 }}>{value.toLocaleString("en-US")}</div>
              <div style={{ font: `500 22px ${FONT}`, color: C.muted, marginTop: 6 }}>{frozen ? "no progress" : "work counter advancing"}</div>
            </div>
          );
        })}
      </div>
      <div style={{ position: "absolute", left: 160, top: 560, display: "flex", alignItems: "center", gap: 36, opacity: ramp(t, c1, c1 + 0.5) }}>
        <svg width="140" height="140" viewBox="0 0 34 34">
          <rect x="6" y="6" width="5" height="24" rx="2" fill={C.fg2} /><rect x="26" y="6" width="5" height="24" rx="2" fill={C.fg2} />
          <line x1="9" y1="17" x2="28" y2="17" stroke={allMoving ? C.teal : C.red} strokeWidth="4" strokeLinecap="round"
            style={{ transformOrigin: "9px 17px", transform: `rotate(${allMoving ? -62 : 0}deg)` }} />
        </svg>
        <div>
          <div style={{ font: `700 46px ${FONT}`, color: allMoving ? C.fg : C.amber }}>
            {allMoving ? "Hardware watchdog kicked" : "uplink stopped: Kickgate acts"}
          </div>
          <div style={{ font: `500 28px ${FONT}`, color: C.fg2, marginTop: 8 }}>only while every counter moves</div>
        </div>
        <div style={{ width: 30, height: 30, borderRadius: "50%", background: C.amber, boxShadow: `0 0 ${40 * kick}px ${C.amber}`, opacity: allMoving ? 1 : 0.2 }} />
      </div>
      <div style={{ position: "absolute", left: 160, top: 770, display: "flex", gap: 24, opacity: ramp(t, freezeAt + 0.8, freezeAt + 1.3) }}>
        {["restart uplink", "restart its group", "save reason · reset"].map((r, i) => (
          <div key={r} style={{ padding: "18px 30px", borderRadius: 16, font: `700 30px ${FONT}`,
            border: `2px solid ${i < rung + 1 ? (i === 2 ? C.red : C.amber) : C.line2}`, color: i < rung + 1 ? C.fg : C.muted,
            background: i < rung + 1 ? (i === 2 ? C.redSoft : C.amberSoft) : C.card, opacity: i === 2 ? 0.5 : 1 }}>
            {i + 1} · {r}
          </div>
        ))}
      </div>
    </AbsoluteFill>
  );
};

export { interpolate, Img, staticFile };
