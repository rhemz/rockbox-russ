// fatdir FILE: list the FAT directory entries in FILE (raw directory sectors,
// e.g. `lark save 0x01070000 0x1000` after ramtest/sd.c read them), long names
// included. No dependencies.
const fs = require('fs');
const b = fs.readFileSync(process.argv[2]);
let lfn = [];
for (let o = 0; o + 32 <= b.length; o += 32) {
  const first = b[o];
  if (first === 0x00) { console.log(`(end of directory at entry ${o / 32})`); break; }
  const attr = b[o + 11];
  if (attr === 0x0f) {                      // long-name piece, stored last first
    const chars = [];
    for (const [s, n] of [[1, 5], [14, 6], [28, 2]])
      for (let i = 0; i < n; i++) chars.push(b.readUInt16LE(o + s + 2 * i));
    lfn.unshift(String.fromCharCode(...chars.filter(c => c !== 0 && c !== 0xffff)));
    continue;
  }
  const short = b.slice(o, o + 8).toString('latin1').trimEnd() +
    (b.slice(o + 8, o + 11).toString('latin1').trim() ? '.' + b.slice(o + 8, o + 11).toString('latin1').trim() : '');
  const name = lfn.length ? lfn.join('') : short;
  lfn = [];
  if (first === 0xe5) { console.log(`  deleted   ${name}`); continue; }
  const kind = attr & 0x08 ? 'volume' : attr & 0x10 ? 'dir' : 'file';
  const cluster = b.readUInt16LE(o + 20) << 16 | b.readUInt16LE(o + 26);
  const flags = [attr & 1 ? 'ro' : '', attr & 2 ? 'hidden' : '', attr & 4 ? 'system' : ''].filter(Boolean).join(',');
  console.log(`  ${kind.padEnd(6)} ${name.padEnd(40)} short ${short.padEnd(12)} cluster ${cluster} size ${b.readUInt32LE(o + 28)}${flags ? ' [' + flags + ']' : ''}`);
}
