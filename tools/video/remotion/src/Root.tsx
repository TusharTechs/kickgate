import React from "react";
import { Composition } from "remotion";
import { Video } from "./Video";
import timeline from "./timeline.json";

export const Root: React.FC = () => (
  <Composition id="Kickgate" component={Video} durationInFrames={timeline.frames} fps={timeline.fps} width={1920} height={1080} />
);
