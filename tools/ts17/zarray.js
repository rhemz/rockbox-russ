// Dump a run of fixed-stride records from an XIP image, naming pointers that
// land on NUL-terminated strings, and expanding in-image config pointers.
// usage: node zarray.js IMAGE BASE START END STRIDE [cfgWords]
const fs = require("fs");
const [img, baseHex, startHex, endHex, strideS, cfgS] = process.argv.slice(2);
const buf = fs.readFileSync(img);
const base = parseInt(baseHex, 16), start = parseInt(startHex, 16), end = parseInt(endHex, 16);
const stride = parseInt(strideS), cfgWords = parseInt(cfgS || "10");
const inImg = (a) => a >= base && a < base + buf.length;
const w = (a) => buf.readUInt32LE(a - base);
const hex = (v) => (v >>> 0).toString(16).padStart(8, "0");
function str(a) {
  if (!inImg(a)) return null;
  let o = a - base, s = "";
  while (o < buf.length && buf[o] >= 0x20 && buf[o] < 0x7f && s.length < 40) s += String.fromCharCode(buf[o++]);
  return buf[o] === 0 && s.length >= 2 ? s : null;
}
for (let a = start; a < end; a += stride) {
  const words = [];
  for (let k = 0; k < stride / 4; k++) words.push(w(a + 4 * k));
  const name = str(words[0]);
  let line = `${hex(a)} ${(name || "?").padEnd(18)} ` + words.slice(1).map(hex).join(" ");
  console.log(line);
  if (inImg(words[1]) && !str(words[1])) {
    const c = [];
    for (let k = 0; k < cfgWords; k++) { const v = w(words[1] + 4 * k); const s = str(v); c.push(s ? `"${s}"` : hex(v)); }
    console.log(`           cfg@${hex(words[1])}: ${c.join(" ")}`);
  }
}
