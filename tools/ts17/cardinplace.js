// cardinplace.js SRC DST DONORS... [--dry] : make the card folder DST hold
// SRC's files WITHOUT taking new space on the card. For a card where data
// written to newly allocated space comes back wrong while rewriting existing
// files works (found 2026-12-25; cardverify.js shows it).
//
// DST is an older copy of the folder (the last build's .rockbox). Each SRC
// file is written over the DST file of the same name when it fits in that
// file's clusters. One that does not fit, or is new, takes over a big-enough
// file from a DONORS folder (older .rockbox copies nobody needs): the donor
// is renamed into place and rewritten. Nothing is deleted except the DST
// file a donor replaces. A new folder is not made (that takes a cluster):
// such files are reported, as are files with no donor.
// CLUSTER (bytes) is the card's allocation unit, default 16384.
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const args = process.argv.slice(2).filter(a => a !== '--dry');
const dry = process.argv.includes('--dry');
const [src, dst, ...donorDirs] = args;
if (!src || !dst) { console.error('usage: node cardinplace.js SRC DST DONORS... [--dry]'); process.exit(2); }
const CLUSTER = Number(process.env.CLUSTER || 16384);
const clusters = n => Math.max(1, Math.ceil(n / CLUSTER));

function walk(dir, base = dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p, base, out);
    else out.push(path.relative(base, p));
  }
  return out;
}
const sha = b => crypto.createHash('sha256').update(b).digest('hex');

function rewrite(file, data) {          // same clusters: no allocation
  const fd = fs.openSync(file, 'r+');
  if (data.length) fs.writeSync(fd, data, 0, data.length, 0);
  fs.ftruncateSync(fd, data.length);
  fs.fsyncSync(fd);
  fs.closeSync(fd);
}

// donors: files of the donor folders, smallest first; empty files own no cluster
const donors = [];
for (const d of donorDirs)
  for (const rel of walk(d)) {
    const p = path.join(d, rel);
    const size = fs.statSync(p).size;
    if (size > 0) donors.push({ p, n: clusters(size) });
  }
donors.sort((a, b) => a.n - b.n);
function takeDonor(n) {
  const i = donors.findIndex(d => d.n >= n);
  return i < 0 ? null : donors.splice(i, 1)[0];
}

let same = 0, inplace = 0, donated = 0;
const noDonor = [], noFolder = [];
for (const rel of walk(src)) {
  const data = fs.readFileSync(path.join(src, rel));
  const d = path.join(dst, rel);
  const exists = fs.existsSync(d);
  const size = exists ? fs.statSync(d).size : 0;
  if (exists && size === data.length && sha(fs.readFileSync(d)) === sha(data)) { same++; continue; }
  if (data.length === 0) {              // an empty file owns no cluster
    if (!fs.existsSync(path.dirname(d))) { noFolder.push(rel); continue; }
    if (!dry) fs.closeSync(fs.openSync(d, 'w'));
    inplace++;
    continue;
  }
  if (exists && size > 0 && clusters(data.length) <= clusters(size)) {
    if (!dry) rewrite(d, data);
    inplace++;
    continue;
  }
  if (!fs.existsSync(path.dirname(d))) { noFolder.push(rel); continue; }
  const donor = takeDonor(clusters(data.length));
  if (!donor) { noDonor.push(rel); continue; }
  if (!dry) {
    if (exists) fs.unlinkSync(d);       // its slot in the folder goes to the donor
    fs.renameSync(donor.p, d);
    rewrite(d, data);
  }
  donated++;
}
console.log(`${same} already the same, ${inplace} rewritten in place, ${donated} put in a donor's clusters` +
            `${dry ? ' (dry run: nothing written)' : ''}`);
if (noDonor.length) console.log(`NO DONOR big enough (${noDonor.length}): ${noDonor.join(', ')}`);
if (noFolder.length) console.log(`NO FOLDER on the card (${noFolder.length}): ${noFolder.join(', ')}`);
process.exit(noDonor.length || noFolder.length ? 1 : 0);
