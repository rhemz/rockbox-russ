// fb2png IN OUT [w h]: a TS17 framebuffer (RGB565, little-endian, as Rockbox
// keeps it) read from the player -> PNG, scaled 3x. No dependencies.
const fs = require('fs'), zlib = require('zlib');
const [inp, out, W = 128, H = 160] = process.argv.slice(2);
const fb = fs.readFileSync(inp), w = +W, h = +H, S = 3;
const raw = Buffer.alloc((w * S * 3 + 1) * h * S);
let o = 0;
for (let y = 0; y < h * S; y++) {
  raw[o++] = 0;
  for (let x = 0; x < w * S; x++) {
    const v = fb.readUInt16LE(((y / S | 0) * w + (x / S | 0)) * 2);
    raw[o++] = ((v >> 11) & 31) * 255 / 31;
    raw[o++] = ((v >> 5) & 63) * 255 / 63;
    raw[o++] = (v & 31) * 255 / 31;
  }
}
const crcT = [];
for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
const crc = b => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const chunk = (t, d) => {
  const l = Buffer.alloc(4); l.writeUInt32BE(d.length);
  const td = Buffer.concat([Buffer.from(t), d]);
  const c = Buffer.alloc(4); c.writeUInt32BE(crc(td));
  return Buffer.concat([l, td, c]);
};
const ihdr = Buffer.alloc(13);
ihdr.writeUInt32BE(w * S, 0); ihdr.writeUInt32BE(h * S, 4); ihdr[8] = 8; ihdr[9] = 2;
fs.writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
  chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
console.log('wrote', out);
