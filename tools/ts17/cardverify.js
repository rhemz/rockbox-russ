// cardverify.js SRC DST : is every file of SRC on the card at DST, byte for
// byte, as the card itself returns it? DST's files are read past Windows'
// file cache (directhash.ps1), so this checks what was really written, which
// cardsync.js's own read-back straight after the copy cannot (the cache
// answers it). Files only in DST are not looked at; files not on the card
// yet (a copy stopped part-way) are counted, not called bad.
// Prints one line per bad file and a summary; exit status 1 if any is bad.
const fs = require('fs');
const os = require('os');
const path = require('path');
const crypto = require('crypto');
const { execFileSync } = require('child_process');

const [src, dst] = process.argv.slice(2);
if (!src || !dst) { console.error('usage: node cardverify.js SRC DST'); process.exit(2); }

function walk(dir, base = dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p, base, out);
    else out.push(path.relative(base, p));
  }
  return out;
}
const sha = p => crypto.createHash('sha256').update(fs.readFileSync(p)).digest('hex');
// Git Bash paths (/e/...) as Windows paths
const win = p => path.resolve(p.replace(/^\/([a-zA-Z])\//, '$1:/'));

const files = walk(src);
const list = path.join(os.tmpdir(), `cardverify-${process.pid}.txt`);
fs.writeFileSync(list, files.map(r => path.join(win(dst), r)).join('\r\n') + '\r\n');
let out;
try {
  out = execFileSync('powershell.exe', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
    path.join(__dirname, 'directhash.ps1'), list],
    { encoding: 'utf8', maxBuffer: 1 << 28 });
} finally {
  fs.unlinkSync(list);
}
const got = out.split(/\r?\n/).filter(Boolean).map(l => l.split('  ')[0]);
let bad = 0, absent = 0;
files.forEach((rel, i) => {
  if (got[i] === 'ERROR 2' || got[i] === 'ERROR 3') { absent++; return; }  // no such file, no such folder
  const want = sha(path.join(src, rel));
  if (got[i] !== want) {
    bad++;
    if (bad <= 30) console.log(`BAD ${rel}: ${got[i] && got[i].startsWith('ERROR') ? got[i] : 'content differs'}`);
  }
});
console.log(`direct verify: ${files.length - bad - absent} of ${files.length} files match on the card, ${bad} bad` +
            (absent ? `, ${absent} not on the card` : ''));
process.exit(bad ? 1 : 0);
