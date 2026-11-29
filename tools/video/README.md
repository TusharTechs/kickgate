# The Kickgate video, as code

Everything in the video is generated from this folder: no stock footage, music or samples.

| Step | Tool | Output |
|---|---|---|
| Narration | `tts.py` with [Kokoro](https://github.com/hexgrad/kokoro) (open weights, Apache-2.0) via `kokoro-onnx`, voice `af_heart`, one clip per scene, sentence by sentence | `vo/*.wav`, `vo/durations.json` (sentence cues) |
| Timeline | `timeline.py`: scene starts from the narration, plus the recorded QNX output and operator-MCP answers the scenes show | `remotion/src/timeline.json` |
| Pictures | `remotion/` (Remotion 4, React): every scene animated against the sentence cues; renders with a local Chrome | `kickgate-silent.mp4` |
| Score and effects | `audio.py`: an original score (A minor, 92 BPM: pads, bass, arpeggio, drums, reverb) and effects, synthesized with numpy and cued from the timeline | `music.wav`, `sfx.wav` |
| Mix | ffmpeg: music ducked under the voice (sidechain), effects, loudness normalized to -14 LUFS | final MP4 |
| Captions | `captions.py` | `.srt` for YouTube |

```bash
python3 tts.py narration.json                       # in a venv with kokoro-onnx, soundfile, numpy + the Kokoro model files
python3 timeline.py <vo_dir> <qnx_output_dir> <live_capture_dir>
cd remotion && npm i && npx remotion render src/index.ts Kickgate out/kickgate-silent.mp4 --browser-executable="<path to Chrome>"
python3 audio.py remotion/src/timeline.json <audio_dir>
python3 captions.py remotion/src/timeline.json kickgate.srt
```

The QNX terminal scene replays output recorded on QNX OS 8.0 in QEMU (`pidin`, `kgctl why`); the fleet scene uses Kickgate Console captures and the operator MCP server's answers from a live run of `scripts/fleet-demo.sh`.
