// Generates the Kickgate brand SVGs in docs/brand/ (mark, logos for light and dark
// backgrounds, social card). The wordmark is Space Grotesk Bold (SIL Open Font
// License 1.1) converted to outlines, so no font is needed to display it.
//   cd tools/brand && npm i opentype.js@1.3.4 @fontsource/space-grotesk@5.0.18 && node make-brand.mjs
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import opentype from "opentype.js";

const here = path.dirname(fileURLToPath(import.meta.url));
const out = path.join(here, "..", "..", "docs", "brand");
const fontFile = path.join(here, "node_modules/@fontsource/space-grotesk/files/space-grotesk-latin-700-normal.woff");
const font = opentype.parse(fs.readFileSync(fontFile).buffer.slice(0));

export const C = { ink: "#0B1622", paper: "#F6F4EE", teal: "#19B39A", amber: "#F5A623", slate: "#5B6B7A" };

// The mark: a K whose upper arm is a rising staircase (a work counter that advances)
// ending in the kick (amber), and whose lower arm is the gate's leg.
function mark(x, y, s, { bg = C.ink, fg = C.paper } = {}) {
  const k = s / 64;
  return `<g transform="translate(${x} ${y}) scale(${k})">
  <rect width="64" height="64" rx="15" fill="${bg}"/>
  <rect x="15" y="13" width="7.5" height="38" rx="3.75" fill="${fg}"/>
  <path d="M26.5 35 L46 50.5" stroke="${fg}" stroke-width="7.5" stroke-linecap="round" fill="none"/>
  <path d="M26.5 32 H32 V25.5 H38.5 V19 H42.5" stroke="${C.teal}" stroke-width="5.5" stroke-linecap="round" stroke-linejoin="round" fill="none"/>
  <circle cx="48.5" cy="17" r="5" fill="${C.amber}"/>
</g>`;
}

function word(text, x, baseline, size, fill) {
  const p = font.getPath(text, x, baseline, size, { kerning: true });
  const bb = p.getBoundingBox();
  return { svg: `<path d="${p.toPathData(2)}" fill="${fill}"/>`, width: bb.x2 - x };
}

function svg(w, h, body, title) {
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${w}" height="${h}" viewBox="0 0 ${w} ${h}" role="img" aria-labelledby="t"><title id="t">${title}</title>\n${body}\n</svg>\n`;
}

fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, "mark.svg"), svg(64, 64, mark(0, 0, 64), "Kickgate"));
fs.writeFileSync(path.join(out, "favicon.svg"), svg(64, 64, mark(0, 0, 64), "Kickgate"));

for (const [name, fg, markBg] of [["logo-light", C.ink, C.ink], ["logo-dark", C.paper, "#13212E"]]) {
  const h = 72, ms = 64;
  const w0 = word("Kickgate", 0, 0, 52, fg).width;
  const wd = word("Kickgate", ms + 18, 52, 52, fg);
  const w = Math.ceil(ms + 18 + w0 + 4);
  fs.writeFileSync(path.join(out, `${name}.svg`), svg(w, h, mark(0, 4, ms, { bg: markBg }) + "\n" + wd.svg, "Kickgate"));
}

// social card 1280x640
{
  const W = 1280, H = 640;
  const t = word("Kickgate", 300, 300, 120, C.paper);
  const tag1 = word("A QNX 8.0 supervisor that finds why a", 300, 384, 40, "#C9D3DC");
  const tag2 = word("station stopped, fixes it, and resets last.", 300, 436, 40, "#C9D3DC");
  const grid = Array.from({ length: 21 }, (_, i) => `<path d="M${i * 64} 0V${H}" stroke="#16263A" stroke-width="1"/>`).join("")
    + Array.from({ length: 11 }, (_, i) => `<path d="M0 ${i * 64}H${W}" stroke="#16263A" stroke-width="1"/>`).join("");
  const steps = `<path d="M300 572 H420 V550 H540 V528 H660 V506 H780" stroke="${C.teal}" stroke-width="6" stroke-linecap="round" stroke-linejoin="round" fill="none"/><circle cx="804" cy="496" r="12" fill="${C.amber}"/>`;
  fs.writeFileSync(path.join(out, "social-card.svg"),
    svg(W, H, `<rect width="${W}" height="${H}" fill="${C.ink}"/>${grid}${mark(96, 196, 168, { bg: "#13212E" })}${t.svg}${tag1.svg}${tag2.svg}${steps}`, "Kickgate"));
}
console.log("wrote", fs.readdirSync(out).join(", "));
