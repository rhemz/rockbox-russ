// Walk a Zephyr XIP image for `struct device` records: {name, config, api,
// state, data, ...}. Finds each NUL-terminated name, the words that point at
// it, and prints the record plus the first words of its config.
// usage: node zdevs.js IMAGE BASE name1 name2 ...
const fs = require("fs");
const [img, baseHex, ...names] = process.argv.slice(2);
const buf = fs.readFileSync(img);
const base = parseInt(baseHex, 16);
const inImg = (a) => a >= base && a < base + buf.length;
const w = (off) => buf.readUInt32LE(off);
const hex = (v) => "0x" + (v >>> 0).toString(16).padStart(8, "0");

function find(name) {
  const pat = Buffer.from(name + "\0", "latin1");
  const hits = [];
  let i = -1;
  while ((i = buf.indexOf(pat, i + 1)) >= 0) {
    if (i === 0 || buf[i - 1] === 0) hits.push(i);
  }
  return hits;
}

for (const name of names) {
  for (const so of find(name)) {
    const sa = base + so;
    for (let o = 0; o + 4 <= buf.length; o += 4) {
      if (w(o) !== sa) continue;
      const rec = [];
      for (let k = 0; k < 6; k++) rec.push(w(o + 4 * k));
      let cfg = "";
      if (inImg(rec[1])) {
        const co = rec[1] - base;
        const cw = [];
        for (let k = 0; k < 8 && co + 4 * k + 4 <= buf.length; k++) cw.push(hex(w(co + 4 * k)));
        cfg = " cfg[" + cw.join(" ") + "]";
      }
      console.log(`${name.padEnd(16)} rec@${hex(base + o)} ${rec.map(hex).join(" ")}${cfg}`);
    }
  }
}
