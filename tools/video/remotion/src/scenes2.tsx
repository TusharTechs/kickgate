// Culprit, reset, real QNX output, fleet + AI, QNX parts, evidence, close.
import React from "react";
import { AbsoluteFill, Img, staticFile, useCurrentFrame } from "remotion";
import { Badge, C, cue, Ent, Flash, FONT, Kicker, Ladder, MONO, ramp, useSpring, useT } from "./kit";
import { Mark } from "./scenes1";
import timeline from "./timeline.json";

/* ------------------------------------------------------------------ culprit */
export const Culprit: React.FC = () => {
  const t = useT();
  const k = (i: number) => cue("culprit", i);
  const lowerA = k(4) + 0.2, lowerB = k(4) + 1.3;
  const reraise = k(5) + 0.3, pause = k(5) + 1.4, pauseDown = k(5) + 2.3;
  let jobPrio = 20 - 19 * ramp(t, lowerA, lowerB);
  if (t >= reraise) jobPrio = 1 + 19 * ramp(t, reraise, reraise + 0.5);
  if (t >= pause) jobPrio = 20 - 19 * ramp(t, pause, pauseDown);
  const svcState: Ent["state"] = t < 0.6 ? "ok" : (t >= lowerB + 0.2 && t < reraise + 0.3) || t >= pauseDown + 0.2 ? "ok" : "stalled";
  const jobState: Ent["state"] = t >= pause ? "paused" : t >= lowerA && t < reraise ? "lowered" : "hot";
  const ents: Ent[] = [
    { id: "s", label: "kickgated", prio: 40, state: "sup", note: "priority 40" },
    { id: "j", label: t >= pause ? "logpack · paused" : "logpack", prio: jobPrio, state: jobState, note: t < lowerA ? "2 threads" : undefined },
    { id: "a", label: "sampler", prio: 12, state: svcState }, { id: "b", label: "uplink", prio: 11, state: svcState },
    { id: "c", label: "writer", prio: 10, state: svcState },
  ];
  const ladderIn = ramp(t, k(1), k(1) + 0.6);
  const scanK = ramp(t, k(2) + 0.3, k(2) + 3.2);
  const threads = [
    { p: "logpack", tid: 1, prio: 20, cpu: 0.0 }, { p: "logpack", tid: 2, prio: 20, cpu: 0.98 }, { p: "kgwebd", tid: 1, prio: 5, cpu: 0.0 },
    { p: "sampler", tid: 1, prio: 12, cpu: 0.0 }, { p: "uplink", tid: 1, prio: 11, cpu: 0.0 }, { p: "io-sock", tid: 3, prio: 21, cpu: 0.01 },
  ];
  return (
    <AbsoluteFill>
      <Kicker text="Find the culprit" />
      <AbsoluteFill style={{ alignItems: "center", justifyContent: "center", opacity: 1 - ramp(t, k(1) - 0.3, k(1)) }}>
        <div style={{ font: `700 180px ${FONT}`, color: C.amber, opacity: ramp(t, 0.6, 1.0) }}>?</div>
        <div style={{ font: `700 54px ${FONT}`, color: C.fg }}>Several services stopped at once.</div>
      </AbsoluteFill>
      <div style={{ position: "absolute", left: 110, top: 170, opacity: ladderIn, transform: `translateY(${(1 - ladderIn) * 40}px)` }}>
        <Ladder width={720} height={700} ents={ents} band={jobState === "hot" && jobPrio > 15 ? [20, 12] : null}
          slots={[40, 20, 12, 11, 10, 1]} scale={1.15} />
        <div style={{ marginTop: 18, display: "flex", gap: 16 }}>
          {t >= lowerA + 0.6 && t < reraise ? <Badge text="SchedSet → priority 1" color={C.teal} o={ramp(t, lowerA + 0.6, lowerA + 1)} /> : null}
          {t >= pause ? <Badge text="raised itself again → paused (SIGSTOP)" color={C.amber} o={ramp(t, pause, pause + 0.4)} /> : null}
        </div>
      </div>
      <div style={{ position: "absolute", left: 900, top: 180, width: 910, opacity: ramp(t, k(2), k(2) + 0.5) * (1 - ramp(t, k(3) - 0.2, k(3) + 0.2)) }}>
        <div style={{ font: `700 26px ${FONT}`, color: C.muted, letterSpacing: ".14em", marginBottom: 16 }}>/proc · CPU USED IN 200 MS, ABOVE THE SERVICES</div>
        {threads.map((th, i) => {
          const above = th.prio >= 10;
          const w = above ? th.cpu * ramp(scanK, i / threads.length, (i + 1) / threads.length) : 0;
          const hit = th.p === "logpack";
          return (
            <div key={i} style={{ display: "flex", alignItems: "center", gap: 20, padding: "14px 20px", marginBottom: 10, borderRadius: 14,
              background: hit && scanK > 0.9 ? C.redSoft : C.card, border: `1.5px solid ${hit && scanK > 0.9 ? C.red : C.line}` }}>
              <div style={{ width: 260, font: `700 28px ${MONO}`, color: C.fg }}>{th.p}<span style={{ color: C.muted }}> · {th.tid}</span></div>
              <div style={{ width: 120, font: `500 24px ${MONO}`, color: C.muted }}>prio {th.prio}</div>
              <div style={{ flex: 1, height: 18, borderRadius: 9, background: C.ink2 }}>
                <div style={{ width: `${w * 100}%`, height: "100%", borderRadius: 9, background: hit ? C.red : C.teal }} />
              </div>
              <div style={{ width: 110, textAlign: "right", font: `700 24px ${FONT}`, color: th.p === "io-sock" ? C.muted : C.fg2 }}>
                {th.p === "io-sock" ? "protected" : ""}
              </div>
            </div>
          );
        })}
        <div style={{ marginTop: 16, font: `700 34px ${FONT}`, color: C.red, opacity: ramp(scanK, 0.9, 1) }}>logpack: the whole process, every thread</div>
      </div>
      <div style={{ position: "absolute", left: 930, top: 260, width: 880, opacity: ramp(t, k(3), k(3) + 0.4) * (1 - ramp(t, k(4) - 0.1, k(4) + 0.3)) }}>
        <div style={{ font: `700 26px ${FONT}`, color: C.muted, letterSpacing: ".14em", marginBottom: 30 }}>OR: A BUSY SERVER WORKING FOR A CLIENT</div>
        <div style={{ display: "flex", alignItems: "center", gap: 30 }}>
          <div style={{ width: 330, padding: "24px 30px", borderRadius: 18, border: `2px solid ${C.red}`, background: C.redSoft, font: `700 36px ${FONT}`, color: C.fg }}>confq<div style={{ font: `500 22px ${FONT}`, color: C.fg2 }}>client · priority 20 · REPLY-blocked</div></div>
          <svg width="160" height="40"><path d="M0 20 H140" stroke={C.fg2} strokeWidth="4" /><path d="M140 8 L158 20 L140 32 Z" fill={C.fg2} /></svg>
          <div style={{ width: 330, padding: "24px 30px", borderRadius: 18, border: `2px solid ${C.line2}`, background: C.card, font: `700 36px ${FONT}`, color: C.fg }}>confd<div style={{ font: `500 22px ${FONT}`, color: C.fg2 }}>server · runs at its client's priority</div></div>
        </div>
        <div style={{ marginTop: 34, font: `700 34px ${FONT}`, color: C.fg }}>The culprit is the client, not the server.</div>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ reset + degraded */
export const Reset: React.FC = () => {
  const t = useT();
  const k = (i: number) => cue("reset", i);
  const saveAt = k(0) + 1.4, resetAt = k(0) + 4.0;
  const ring = ramp(t, saveAt + 0.6, resetAt);
  const resets = t < k(2) + 0.5 ? (t >= resetAt ? 1 : 0) : t < k(2) + 1.2 ? 2 : 3;
  const degraded = t >= k(2) + 2.0;
  return (
    <AbsoluteFill>
      <Kicker text="Reset last · keep the reason" color={C.amber} />
      <div style={{ position: "absolute", left: 140, top: 210, display: "flex", gap: 60, opacity: 1 - ramp(t, k(1) - 0.3, k(1)) }}>
        <div style={{ width: 760, padding: 40, borderRadius: 26, background: C.card, border: `1.5px solid ${C.line}` }}>
          <div style={{ font: `700 24px ${FONT}`, color: C.muted, letterSpacing: ".14em" }}>SAVED BEFORE THE RESET · /data/kickgate/cause.json</div>
          <div style={{ marginTop: 20, font: `500 26px/1.6 ${MONO}`, color: C.fg2 }}>
            {['"cause": "service-stalled"', '"stalled": ["uplink"]', '"service_restarts": 2', '"group_restarted": true', '"decision": "stopped kicking"'].map((l, i) => (
              <div key={i} style={{ opacity: ramp(t, saveAt + i * 0.18, saveAt + 0.2 + i * 0.18) }}>{l}</div>
            ))}
          </div>
        </div>
        <div style={{ textAlign: "center" }}>
          <svg width="300" height="300" viewBox="0 0 100 100">
            <circle cx="50" cy="50" r="42" stroke={C.line2} strokeWidth="6" fill="none" />
            <circle cx="50" cy="50" r="42" stroke={C.red} strokeWidth="6" fill="none" strokeDasharray={264} strokeDashoffset={264 * ring}
              transform="rotate(-90 50 50)" strokeLinecap="round" />
            <text x="50" y="56" textAnchor="middle" fill={C.fg} style={{ font: `700 14px ${FONT}` }}>{t < resetAt ? "not kicked" : "RESET"}</text>
          </svg>
          <div style={{ font: `700 30px ${FONT}`, color: C.fg2 }}>hardware watchdog</div>
        </div>
      </div>
      <Flash t={t} at={resetAt} />
      <div style={{ position: "absolute", left: 140, right: 140, top: 230, opacity: ramp(t, k(1), k(1) + 0.4) }}>
        <div style={{ font: `700 74px ${FONT}`, color: C.fg }}>Boot {1 + resets}</div>
        <div style={{ marginTop: 24, padding: "26px 34px", borderRadius: 20, background: C.card, border: `2px solid ${C.teal}`, font: `500 34px ${FONT}`, color: C.fg, width: 1300 }}>
          kgctl why: <span style={{ color: C.fg2 }}>“uplink had stopped doing work and did not recover after being restarted, so Kickgate stopped kicking the hardware watchdog.”</span>
        </div>
        <div style={{ marginTop: 50, display: "flex", alignItems: "center", gap: 26, opacity: ramp(t, k(2), k(2) + 0.4) }}>
          <div style={{ font: `700 34px ${FONT}`, color: C.muted }}>watchdog resets in a row</div>
          {[1, 2, 3].map((n) => (
            <div key={n} style={{ width: 64, height: 64, borderRadius: "50%", display: "grid", placeItems: "center", font: `700 30px ${FONT}`,
              background: resets >= n ? C.redSoft : C.card, border: `2px solid ${resets >= n ? C.red : C.line2}`, color: C.fg }}>{n}</div>
          ))}
          {degraded ? <Badge text="degraded mode · staying up" color={C.amber} o={ramp(t, k(2) + 2.0, k(2) + 2.4)} size={30} /> : null}
        </div>
        <div style={{ marginTop: 40, display: "flex", gap: 20, opacity: ramp(t, k(2) + 2.3, k(2) + 2.8) }}>
          {[["sampler", "ok"], ["uplink", "retrying"], ["writer", "ok"]].map(([n, s]) => (
            <div key={n} style={{ padding: "16px 28px", borderRadius: 14, font: `700 30px ${FONT}`, border: `2px solid ${s === "ok" ? C.teal : C.amber}`,
              background: s === "ok" ? C.tealSoft : C.amberSoft, color: C.fg }}>{n} <span style={{ color: C.fg2, fontWeight: 500 }}>· {s === "ok" ? "working" : "retried, backing off"}</span></div>
          ))}
        </div>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ real QNX output */
const Term: React.FC<{ lines: { text: string; at: number; color?: string; bold?: boolean }[]; t: number }> = ({ lines, t }) => {
  const visible = lines.filter((l) => t >= l.at);
  const tail = visible.slice(-17);
  return (
    <div style={{ font: `500 25px/1.5 ${MONO}`, color: C.fg2, whiteSpace: "pre" }}>
      {tail.map((l, i) => {
        const typed = l.text.startsWith("# ") ? Math.floor(ramp(t, l.at, l.at + 0.5) * l.text.length) : l.text.length;
        return <div key={i} style={{ color: l.color ?? (l.text.startsWith("# ") ? C.teal : C.fg2), fontWeight: l.bold ? 700 : 500 }}>{l.text.slice(0, typed) || " "}</div>;
      })}
    </div>
  );
};

export const Real: React.FC = () => {
  const t = useT();
  const q = timeline.qnx;
  const k = (i: number) => cue("real", i);
  const trim = (s: string) => s.replace(/\s{2,}/g, "  ").replace(/system\/bin\//, "");
  const lines: { text: string; at: number; color?: string; bold?: boolean }[] = [];
  q.boot.forEach((l, i) => lines.push({ text: l, at: 0.2 + i * 0.25, color: C.muted }));
  lines.push({ text: "# pidin -f anpU", at: 2.4 });
  q.before.slice(1).forEach((l, i) => lines.push({ text: trim(l), at: 3.0 + i * 0.15 }));
  lines.push({ text: "# logpack -p 20 -t 2 &      # a runaway job at priority 20", at: k(1) });
  lines.push({ text: "# pidin -f anp | grep logpack", at: k(1) + 2.2 });
  q.after.filter((l) => l.includes("logpack") && l.includes("1f")).slice(0, 2).forEach((l, i) => lines.push({ text: trim(l), at: k(1) + 2.8 + i * 0.2, color: C.teal, bold: true }));
  lines.push({ text: "# kgctl why", at: k(2) });
  q.after.slice(q.after.findIndex((l) => l.startsWith("Now")), q.after.findIndex((l) => l.startsWith("Now")) + 9)
    .forEach((l, i) => lines.push({ text: l.slice(0, 104), at: k(2) + 0.6 + i * 0.22 }));
  const win = useSpring(0.1, 15);
  return (
    <AbsoluteFill>
      <Kicker text="Real QNX 8.0 output" />
      <div style={{ position: "absolute", left: 140, right: 140, top: 160, height: 760, borderRadius: 22, overflow: "hidden",
        background: "#07111A", border: `1.5px solid ${C.line2}`, boxShadow: "0 40px 120px rgba(0,0,0,.5)", transform: `scale(${0.94 + 0.06 * win})`, opacity: win }}>
        <div style={{ height: 56, display: "flex", alignItems: "center", gap: 12, padding: "0 22px", background: C.card, borderBottom: `1px solid ${C.line}` }}>
          {["#FF5F57", "#FEBC2E", "#28C840"].map((c) => <span key={c} style={{ width: 16, height: 16, borderRadius: "50%", background: c }} />)}
          <span style={{ marginLeft: 16, font: `500 22px ${FONT}`, color: C.muted }}>root@kickgate · QNX OS 8.0 · QEMU · recorded output</span>
        </div>
        <div style={{ padding: "24px 34px" }}><Term lines={lines} t={t} /></div>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ fleet + AI */
export const Fleet: React.FC = () => {
  const t = useT();
  const k = (i: number) => cue("fleet", i);
  const shots = ["shots/fleet0.png", "shots/fleet1.png", "shots/fleet2.png"];
  const idx = t < 4.5 ? 0 : t < 8.5 ? 1 : 2;
  const zoom = 1.02 + 0.06 * ((t % 4.5) / 4.5);
  const chat = ramp(t, k(1), k(1) + 0.6);
  const m = timeline.mcp;
  return (
    <AbsoluteFill>
      <Kicker text="The fleet · and an AI assistant" />
      <div style={{ position: "absolute", left: 110, top: 160, width: chat > 0 ? 1080 - 0 * chat : 1700, height: 760, borderRadius: 20, overflow: "hidden",
        border: `1.5px solid ${C.line2}`, background: C.card, boxShadow: "0 40px 120px rgba(0,0,0,.5)", transition: "none",
        transform: `translateX(${0}px)` }}>
        <div style={{ height: 50, display: "flex", alignItems: "center", gap: 10, padding: "0 20px", background: C.card2, borderBottom: `1px solid ${C.line}` }}>
          {["#FF5F57", "#FEBC2E", "#28C840"].map((c) => <span key={c} style={{ width: 14, height: 14, borderRadius: "50%", background: c }} />)}
          <span style={{ marginLeft: 14, font: `500 20px ${FONT}`, color: C.muted }}>Kickgate Console · live · 3 stations</span>
        </div>
        {shots.map((s, i) => (
          <Img key={s} src={staticFile(s)} style={{ position: "absolute", top: 50, left: 0, width: "100%", objectFit: "cover", objectPosition: "left top",
            opacity: i === idx ? 1 : 0, transform: `scale(${i === idx ? zoom : 1})`, transformOrigin: "20% 20%" }} />
        ))}
      </div>
      <div style={{ position: "absolute", right: 110, top: 160, width: 600, opacity: chat, transform: `translateX(${(1 - chat) * 80}px)` }}>
        <div style={{ font: `700 22px ${FONT}`, color: C.muted, letterSpacing: ".14em", marginBottom: 14 }}>OPERATOR MCP · READ-ONLY TOOLS</div>
        <div style={{ marginLeft: 90, padding: "18px 24px", borderRadius: "20px 20px 4px 20px", background: C.teal, color: "#04110E", font: `700 28px ${FONT}` }}>
          Which stations need attention, and why?
        </div>
        <div style={{ margin: "16px 0", font: `500 20px ${MONO}`, color: C.muted, opacity: ramp(t, k(1) + 1.2, k(1) + 1.6) }}>⚙ fleet_attention()</div>
        <div style={{ padding: "20px 24px", borderRadius: "20px 20px 20px 4px", background: C.card2, border: `1.5px solid ${C.line2}`,
          font: `500 23px/1.5 ${FONT}`, color: C.fg, opacity: ramp(t, k(1) + 1.8, k(1) + 2.4) }}>
          {m.attention.slice(0, 2).map((a) => (
            <div key={a.station} style={{ marginBottom: 12 }}>
              <b style={{ color: a.state === "degraded" ? C.amber : C.teal }}>{a.station}</b> <span style={{ color: C.muted }}>· {a.state}</span>
              <div style={{ color: C.fg2 }}>{a.headline}</div>
            </div>
          ))}
        </div>
        <div style={{ marginTop: 26, font: `700 40px ${FONT}`, color: C.fg, opacity: ramp(t, k(2), k(2) + 0.4) }}>
          The station decides. <span style={{ color: C.teal }}>The AI explains.</span>
        </div>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ QNX parts */
export const Qnx: React.FC = () => {
  const t = useT();
  const k = (i: number) => cue("qnx", i);
  const reveal = ramp(t, 0.2, 2.2);
  const K = 1600 / 1200, X0 = 160, Y0 = 170;
  const marks = [
    { at: k(1), end: k(2), text: "Resource managers · /dev/kickgate", box: [80, 196, 520, 150] },
    { at: k(2), end: k(3), text: "System Launch and Monitor restarts", box: [610, 192, 178, 56] },
    { at: k(3), end: k(4), text: "Restartable driver · adopts the running timer", box: [74, 98, 714, 74] },
  ];
  return (
    <AbsoluteFill>
      <Kicker text="Built from QNX parts" />
      <div style={{ position: "absolute", left: X0, top: Y0, width: 1600, height: 853, clipPath: `inset(0 ${100 - reveal * 100}% 0 0)`,
        opacity: 1 - ramp(t, k(4) - 0.2, k(4) + 0.3) * 0.7 }}>
        <Img src={staticFile("architecture-dark.svg")} style={{ width: 1600, borderRadius: 22 }} />
      </div>
      {marks.map((m) => {
        const o = ramp(t, m.at - 0.1, m.at + 0.2) * (1 - ramp(t, m.end, m.end + 0.15));
        if (o <= 0) return null;
        const [x, y, w, h] = m.box;
        return (
          <div key={m.text}>
            <div style={{ position: "absolute", left: X0 + x * K - 8, top: Y0 + y * K - 8, width: w * K + 16, height: h * K + 16, borderRadius: 18,
              border: `3px solid ${C.amber}`, boxShadow: `0 0 40px ${C.amber}55, inset 0 0 30px ${C.amber}22`, opacity: o }} />
            {/* the label sits outside the diagram, so it never covers its text */}
            <div style={{ position: "absolute", right: 160, top: 70, opacity: o }}>
              <Badge text={m.text} color={C.amber} size={24} />
            </div>
          </div>
        );
      })}
      <div style={{ position: "absolute", left: 360, right: 360, top: 290, padding: "34px 40px", borderRadius: 24, background: "#07111A",
        border: `2px solid ${C.teal}`, opacity: ramp(t, k(4), k(4) + 0.4), transform: `translateY(${(1 - ramp(t, k(4), k(4) + 0.4)) * 30}px)` }}>
        <div style={{ font: `700 28px ${FONT}`, color: C.fg, marginBottom: 16 }}>Security policy, recorded by secpolgenerate</div>
        <div style={{ font: `500 28px/1.55 ${MONO}`, color: C.fg2, whiteSpace: "pre" }}>
{`allow kg_qwdtd_t self:ability {
    io:0
    `}<span style={{ color: C.amber, fontWeight: 700 }}>mem_phys:4273811456-4273815551</span>{`   ← only its own register page
    priority:0-50
};
allow kg_kgwebd_t self:ability { nonroot  setuid:1000 ... };`}
        </div>
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ evidence */
const Counter: React.FC<{ to: number; t: number; at: number; label: string; color?: string; suffix?: string }> = ({ to, t, at, label, color = C.teal, suffix = "" }) => {
  const v = Math.round(to * ramp(t, at, at + 1.2));
  return (
    <div style={{ padding: "30px 36px", borderRadius: 24, background: C.card, border: `1.5px solid ${C.line}`, opacity: ramp(t, at - 0.2, at + 0.2), minWidth: 360 }}>
      <div style={{ font: `700 96px ${FONT}`, color, letterSpacing: "-.02em" }}>{v}{suffix}</div>
      <div style={{ font: `500 28px ${FONT}`, color: C.fg2 }}>{label}</div>
    </div>
  );
};

export const Evidence: React.FC = () => {
  const t = useT();
  const k = (i: number) => cue("evidence", i);
  return (
    <AbsoluteFill>
      <Kicker text="Evidence" />
      <div style={{ position: "absolute", left: 140, top: 190, display: "flex", gap: 34 }}>
        <Counter to={340} t={t} at={0.3} label="runs on QNX 8.0, pre-registered" />
        <Counter to={0} t={t} at={0.9} label="false resets in healthy runs" />
        <Counter to={20} t={t} at={1.5} label="of 20 broken drivers rejected" suffix="/20" color={C.amber} />
      </div>
      <div style={{ position: "absolute", left: 140, top: 520, display: "flex", alignItems: "center", gap: 40, opacity: ramp(t, k(1), k(1) + 0.4) }}>
        <div style={{ padding: "26px 34px", borderRadius: 20, border: `2px solid ${C.red}`, background: C.redSoft }}>
          <div style={{ font: `700 24px ${FONT}`, color: C.muted, letterSpacing: ".12em" }}>CAMPAIGN 1 · RUNAWAY JOB</div>
          <div style={{ font: `700 44px ${FONT}`, color: C.red }}>rule failed · 0/10</div>
          <div style={{ font: `500 24px ${FONT}`, color: C.fg2 }}>the cause blamed a starved service</div>
        </div>
        <svg width="120" height="40"><path d="M0 20 H100" stroke={C.fg2} strokeWidth="4" /><path d="M100 8 L118 20 L100 32 Z" fill={C.fg2} /></svg>
        <div style={{ padding: "26px 34px", borderRadius: 20, border: `2px solid ${C.teal}`, background: C.tealSoft, opacity: ramp(t, k(1) + 1.6, k(1) + 2.0) }}>
          <div style={{ font: `700 24px ${FONT}`, color: C.muted, letterSpacing: ".12em" }}>CAMPAIGNS 2–4 · CULPRIT SCAN</div>
          <div style={{ font: `700 44px ${FONT}`, color: C.teal }}>every judged rule passes</div>
          <div style={{ font: `500 24px ${FONT}`, color: C.fg2 }}>shipped image, and with the security policy</div>
        </div>
      </div>
      <div style={{ position: "absolute", left: 140, top: 790, font: `500 34px ${FONT}`, color: C.fg, opacity: ramp(t, k(2), k(2) + 0.4) }}>
        <span style={{ color: C.amber, fontWeight: 700 }}>qdrv-oracle</span> judges the driver from QEMU's trace: accepted 30/30, broken drivers rejected 20/20.
      </div>
    </AbsoluteFill>
  );
};

/* ------------------------------------------------------------------ close */
export const Close: React.FC = () => {
  const t = useT();
  const s = useSpring(0.1, 14);
  const f = useCurrentFrame();
  return (
    <AbsoluteFill style={{ alignItems: "center", justifyContent: "center" }}>
      <div style={{ transform: `scale(${0.85 + 0.15 * s})`, opacity: s, display: "flex", alignItems: "center", gap: 36 }}>
        <Mark size={160} draw={1} />
        <div style={{ font: `700 130px ${FONT}`, letterSpacing: "-.03em", color: C.fg }}>Kickgate</div>
      </div>
      <div style={{ marginTop: 30, font: `700 58px ${FONT}`, color: C.teal, opacity: ramp(t, 0.8, 1.3) }}>Keep it working.</div>
      <div style={{ marginTop: 50, font: `500 28px ${FONT}`, color: C.muted, opacity: ramp(t, 1.6, 2.2) }}>
        QNX OS 8.0 · open source (Apache-2.0) · emulator results, no safety claims
      </div>
      <div style={{ position: "absolute", bottom: 0, left: 0, right: 0, height: 6, background: `linear-gradient(90deg, ${C.teal}, ${C.amber})`,
        transform: `scaleX(${ramp(t, 0.3, 3)})`, transformOrigin: "left", opacity: 0.8 + 0.2 * Math.sin(f / 10) }} />
    </AbsoluteFill>
  );
};
