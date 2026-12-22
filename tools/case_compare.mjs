import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';

const crcTable = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
  return t;
})();
const crc32 = (b) => { let c = 0xffffffff; for (let i = 0; i < b.length; i++) c = crcTable[(c ^ b[i]) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'ascii'), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
function png(w, h, rgb) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2;
  const raw = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0; y < h; y++) rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk('IHDR', ihdr), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}
function readPgm(path) {
  const b = readFileSync(path);
  const px = b.subarray('P5\n128 64\n255\n'.length);
  const on = new Uint8Array(128 * 64);
  for (let i = 0; i < on.length; i++) on[i] = px[i] > 127 ? 1 : 0;
  return on;
}

// Side by side: lowercase vs uppercase, at 4x and at true 1x.
const A = readPgm('preview-today.pgm');
const B = readPgm('preview-today-upper.pgm');
const Z = 4, GAP = 16, LBL = 22;
const W = 128 * Z * 2 + GAP, H = 64 * Z + GAP + 64 + LBL;
const rgb = Buffer.alloc(W * H * 3);
for (let i = 0; i < rgb.length; i += 3) { rgb[i] = 22; rgb[i + 1] = 24; rgb[i + 2] = 28; }
const put = (x, y, lit) => {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  const o = (y * W + x) * 3;
  if (lit) { rgb[o] = 240; rgb[o + 1] = 243; rgb[o + 2] = 246; }
  else { rgb[o] = 10; rgb[o + 1] = 11; rgb[o + 2] = 13; }
};
const blit = (on, ox, oy, z) => {
  for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) {
    const lit = on[y * 128 + x];
    for (let dy = 0; dy < z; dy++) for (let dx = 0; dx < z; dx++) put(ox + x * z + dx, oy + y * z + dy, lit);
  }
};
blit(A, 0, 0, Z);
blit(B, 128 * Z + GAP, 0, Z);
blit(A, 0, 64 * Z + GAP, 1);
blit(B, 128 * Z + GAP, 64 * Z + GAP, 1);
writeFileSync('preview-case.png', png(W, H, rgb));
console.log('preview-case.png', W + 'x' + H);