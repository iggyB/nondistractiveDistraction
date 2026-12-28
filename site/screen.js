// A terminal for the web page: shows the cells that web.c draws on a canvas.
// Blocks, dots and lines are drawn here, exactly to the edges of a cell, so that
// pictures have no seams; everything else comes from the font.

import createModule from "./ndd.mjs";

const FONT = '"DejaVu Sans Mono", monospace';
const RGB = 0x1000000;                  // COLOUR_RGB in src/term.h
const GROUND = [0x0c, 0x0f, 0x18];      // the terminal's own background

const pack = (r, g, b) => (0xff000000 | b << 16 | g << 8 | r) >>> 0;

// The 256 colours of a terminal, as pixels.
const palette = new Uint32Array(256);
for (let i = 0; i < 256; i++) {
  const step = [0, 95, 135, 175, 215, 255];
  const basic = [0x000000, 0xcd3131, 0x0dbc79, 0xe5e510, 0x2472c8, 0xbc3fbc, 0x11a8cd, 0xe5e5e5,
    0x666666, 0xf14c4c, 0x23d18b, 0xf5f543, 0x3b8eea, 0xd670d6, 0x29b8db, 0xffffff];
  if (i < 16) palette[i] = pack(basic[i] >> 16, basic[i] >> 8 & 255, basic[i] & 255);
  else if (i < 232) palette[i] = pack(step[Math.floor((i - 16) / 36)], step[Math.floor((i - 16) / 6) % 6], step[(i - 16) % 6]);
  else palette[i] = pack(8 + 10 * (i - 232), 8 + 10 * (i - 232), 8 + 10 * (i - 232));
}
const ground = pack(...GROUND);

const colour = (c) => c & RGB ? pack(c >> 16 & 255, c >> 8 & 255, c & 255) : palette[c & 255];

export async function loadNdd() {
  const [module] = await Promise.all([createModule(), document.fonts.load(`16px ${FONT}`)]);
  return module;
}

export class Screen {
  constructor(canvas, ndd) {
    this.canvas = canvas;
    this.ndd = ndd;
    this.ctx = canvas.getContext("2d", { alpha: false });
    this.pen = document.createElement("canvas").getContext("2d", { willReadFrequently: true });
  }

  // cellW, cellH: size of a character in pixels of the canvas.
  resize(cols, rows, cellW, cellH) {
    Object.assign(this, { cols, rows, cellW, cellH, masks: new Map() });
    this.canvas.width = cols * cellW;
    this.canvas.height = rows * cellH;
    this.pen.canvas.width = cellW;
    this.pen.canvas.height = cellH;
    this.image = this.ctx.createImageData(this.canvas.width, this.canvas.height);
    this.pixels = new Uint32Array(this.image.data.buffer);
    this.shown = new Uint32Array(cols * rows * 3).fill(0xffffffff);
    this.ndd._web_size(cols, rows);
  }

  frame(dt, hour) {
    const at = this.ndd._web_frame(dt, hour) >> 2;
    const { cols, rows, cellW, cellH, shown, pixels } = this;
    const cells = this.ndd.HEAPU32.subarray(at, at + cols * rows * 3);
    const width = cols * cellW;
    let first = rows, last = -1;

    for (let i = 0, k = 0; i < cols * rows; i++, k += 3) {
      const ch = cells[k], fg = cells[k + 1], bg = cells[k + 2];
      if (ch === shown[k] && fg === shown[k + 1] && bg === shown[k + 2]) continue;
      shown[k] = ch;
      shown[k + 1] = fg;
      shown[k + 2] = bg;

      const row = Math.floor(i / cols);
      if (row < first) first = row;
      last = row;
      const back = bg ? colour(bg) : ground, front = colour(fg);
      let p = row * cellH * width + (i % cols) * cellW;
      if (ch === 0x20) {
        for (let y = 0; y < cellH; y++, p += width) pixels.fill(back, p, p + cellW);
        continue;
      }
      const mask = this.masks.get(ch) ?? this.makeMask(ch);
      const fr = front & 255, fgr = front >> 8 & 255, fb = front >> 16 & 255;
      const br = back & 255, bgr = back >> 8 & 255, bb = back >> 16 & 255;
      for (let y = 0, m = 0; y < cellH; y++, p += width - cellW)
        for (let x = 0; x < cellW; x++, m++, p++) {
          const a = mask[m];
          pixels[p] = a === 0 ? back : a === 255 ? front :
            pack(br + ((fr - br) * a >> 8), bgr + ((fgr - bgr) * a >> 8), bb + ((fb - bb) * a >> 8));
        }
    }
    if (last >= first)
      this.ctx.putImageData(this.image, 0, 0, 0, first * cellH, width, (last - first + 1) * cellH);
  }

  // How much of each pixel of a cell a character covers, 0..255.
  makeMask(ch) {
    const { cellW: w, cellH: h, pen } = this;
    const midX = Math.round(w / 2), midY = Math.round(h / 2);
    const thin = Math.max(1, Math.round(w / 9));
    const rect = (x, y, x2, y2) => pen.fillRect(x, y, x2 - x, y2 - y);

    pen.clearRect(0, 0, w, h);
    pen.fillStyle = pen.strokeStyle = "#fff";
    pen.globalAlpha = 1;
    if (ch >= 0x2800 && ch <= 0x28ff) {                       // Braille: 2 x 4 dots
      const bits = [[0x01, 0x08], [0x02, 0x10], [0x04, 0x20], [0x40, 0x80]];
      const r = Math.max(0.6, w * 0.14);
      for (let y = 0; y < 4; y++)
        for (let x = 0; x < 2; x++)
          if (ch & bits[y][x]) {
            pen.beginPath();
            pen.arc(w * (x + 0.5) / 2, h * (y + 0.5) / 4, r, 0, 7);
            pen.fill();
          }
    } else if (ch === 0x2580) rect(0, 0, w, midY);            // blocks
    else if (ch >= 0x2581 && ch <= 0x2588) rect(0, h - Math.round(h * (ch - 0x2580) / 8), w, h);
    else if (ch >= 0x2589 && ch <= 0x258f) rect(0, 0, Math.round(w * (0x2590 - ch) / 8), h);
    else if (ch === 0x2590) rect(midX, 0, w, h);
    else if (ch >= 0x2591 && ch <= 0x2593) {
      pen.globalAlpha = (ch - 0x2590) / 4;
      rect(0, 0, w, h);
    } else if (ch >= 0x2596 && ch <= 0x259f) {                // quadrants: UL 1, UR 2, LL 4, LR 8
      const q = [4, 8, 1, 13, 9, 7, 11, 2, 6, 14][ch - 0x2596];
      if (q & 1) rect(0, 0, midX, midY);
      if (q & 2) rect(midX, 0, w, midY);
      if (q & 4) rect(0, midY, midX, h);
      if (q & 8) rect(midX, midY, w, h);
    } else if (ch === 0x2500) rect(0, midY, w, midY + thin);  // lines
    else if (ch === 0x2501) rect(0, midY - thin, w, midY + 2 * thin);
    else if (ch === 0x2578) rect(0, midY - thin, midX, midY + 2 * thin);
    else if (ch === 0x2502) rect(midX, 0, midX + thin, h);
    else if (ch === 0x2514) {
      rect(midX, 0, midX + thin, midY + thin);
      rect(midX, midY, w, midY + thin);
    } else if (ch >= 0x256d && ch <= 0x2570) {                // rounded corners
      const right = ch === 0x256d || ch === 0x2570, down = ch <= 0x256e;
      const x = midX + thin / 2, y = midY + thin / 2, r = w - x;
      pen.lineWidth = thin;
      pen.beginPath();
      pen.moveTo(x, down ? h : 0);
      pen.lineTo(x, down ? y + r : y - r);
      pen.quadraticCurveTo(x, y, right ? w : 0, y);
      pen.stroke();
    } else if (ch === 0x2571 || ch === 0x2572) {
      pen.lineWidth = thin;
      pen.beginPath();
      pen.moveTo(0, ch === 0x2571 ? h : 0);
      pen.lineTo(w, ch === 0x2571 ? 0 : h);
      pen.stroke();
    } else {
      pen.font = `${w / 0.602}px ${FONT}`;
      pen.textBaseline = "alphabetic";
      pen.textAlign = "center";
      pen.fillText(String.fromCodePoint(ch), w / 2, h * 0.79);
    }

    const data = pen.getImageData(0, 0, w, h).data, mask = new Uint8Array(w * h);
    for (let i = 0; i < mask.length; i++) mask[i] = data[4 * i + 3];
    this.masks.set(ch, mask);
    return mask;
  }
}
