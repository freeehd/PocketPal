import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';

const crcTable = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();
const crc32 = (b) => {
  let c = 0xffffffff;
  for (let i = 0; i < b.length; i++) c = crcTable[(c ^ b[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
};
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'ascii'), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
function png(w, h, rgb) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 2;
  const raw = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0; y < h; y++) rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk('IHDR', ihdr), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}

function readPgm(path) {
  const b = readFileSync(path);
  // P5\n128 64\n255\n
  const header = 'P5\n128 64\n255\n';
  const px = b.subarray(header.length);
  const on = new Uint8Array(128 * 64);
  for (let i = 0; i < on.length; i++) on[i] = px[i] > 127 ? 1 : 0;
  return on;
}

const ZOOM = 6, PAD = 14;
for (const name of ['home', 'today', 'focus']) {
  const on = readPgm(`preview-${name}.pgm`);
  const w = 128 * ZOOM, h = 64 * ZOOM + PAD + 64;
  const rgb = Buffer.alloc(w * h * 3);
  for (let i = 0; i < rgb.length; i += 3) { rgb[i] = 20; rgb[i + 1] = 22; rgb[i + 2] = 26; }
  const put = (x, y, lit) => {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    const o = (y * w + x) * 3;
    if (lit) { rgb[o] = 238; rgb[o + 1] = 242; rgb[o + 2] = 246; }
    else { rgb[o] = 8; rgb[o + 1] = 9; rgb[o + 2] = 11; }
  };
  for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) {
    const lit = on[y * 128 + x];
    for (let dy = 0; dy < ZOOM; dy++) for (let dx = 0; dx < ZOOM; dx++) put(x * ZOOM + dx, y * ZOOM + dy, lit);
  }
  const base = 64 * ZOOM + PAD;
  for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) put(x, base + y, on[y * 128 + x]);
  writeFileSync(`preview-${name}.png`, png(w, h, rgb));
  console.log(`preview-${name}.png ${w}x${h}`);
}