import React from "react";
import { AbsoluteFill, Sequence } from "remotion";
import { Backdrop, Captions } from "./kit";
import { Hook, Intro, Problem, Progress, Title } from "./scenes1";
import { Close, Culprit, Evidence, Fleet, Qnx, Real, Reset } from "./scenes2";
import timeline from "./timeline.json";

const SCENES: Record<string, React.FC> = {
  hook: Hook, title: Title, problem: Problem, progress: Progress, culprit: Culprit, reset: Reset,
  real: Real, fleet: Fleet, qnx: Qnx, evidence: Evidence, close: Close,
};

export const Video: React.FC = () => (
  <AbsoluteFill style={{ background: "#0B1622" }}>
    <Backdrop />
    <Sequence durationInFrames={Math.round(timeline.intro * timeline.fps)}><Intro /></Sequence>
    {timeline.scenes.map((s) => {
      const S = SCENES[s.id];
      return (
        <Sequence key={s.id} from={s.from} durationInFrames={s.frames}>
          <S />
          {s.id !== "close" && s.id !== "title" ? <Captions id={s.id} /> : null}
        </Sequence>
      );
    })}
  </AbsoluteFill>
);
