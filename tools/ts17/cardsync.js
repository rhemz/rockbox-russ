// cardsync.js SRC DST [--dry] : make DST hold every file of SRC (by SHA-256),
// copying only the files that are missing or differ, each written and fsynced;
// then hash every file again and report. Files only in DST are listed, not removed.
// CARDSYNC_UNTIL=HH:MM (today, local time) stops the copy between two files at
// that time: what was copied is checked, the rest is reported as left, and the
// same command later goes on from there.
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const [src, dst, flag] = process.argv.slice(2);
const dry = flag === '--dry';
if (!src || !dst) { console.error('usage: node cardsync.js SRC DST [--dry]'); process.exit(2); }

function walk(dir, base = dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p, base, out);
    else out.push(path.relative(base, p));
  }
  return out;
}
const sha = p => crypto.createHash('sha256').update(fs.readFileSync(p)).digest('hex');

const files = walk(src);
let until = 0;
if (process.env.CARDSYNC_UNTIL) {
  const [h, m] = process.env.CARDSYNC_UNTIL.split(':').map(Number);
  until = new Date().setHours(h, m, 0, 0);
}
let copied = 0, same = 0, left = 0;
const present = [];
for (const rel of files) {
  if (until && Date.now() >= until) { left = files.length - present.length; break; }
  const s = path.join(src, rel), d = path.join(dst, rel);
  let differ = true;
  if (fs.existsSync(d) && fs.statSync(d).size === fs.statSync(s).size)
    differ = sha(s) !== sha(d);
  if (!differ) { same++; present.push(rel); continue; }
  copied++;
  if (dry) { console.log('would copy', rel); continue; }
  fs.mkdirSync(path.dirname(d), { recursive: true });
  const data = fs.readFileSync(s);
  const fd = fs.openSync(d, 'w');
  fs.writeSync(fd, data);
  fs.fsyncSync(fd);
  fs.closeSync(fd);
  present.push(rel);
}
console.log(`${files.length} files: ${copied} ${dry ? 'to copy' : 'copied'}, ${same} already the same` +
            (left ? `, ${left} LEFT (stopped at ${process.env.CARDSYNC_UNTIL})` : ''));
if (dry) process.exit(0);

let bad = 0;
for (const rel of present) {
  const d = path.join(dst, rel);
  if (!fs.existsSync(d) || sha(path.join(src, rel)) !== sha(d)) { bad++; console.log('DIFFERS', rel); }
}
const extra = walk(dst).filter(r => !files.includes(r));
console.log(`verify: ${present.length - bad} match, ${bad} differ; ${extra.length} only on the card`);
for (const r of extra.slice(0, 20)) console.log('  only on card:', r);
process.exit(bad ? 1 : 0);
