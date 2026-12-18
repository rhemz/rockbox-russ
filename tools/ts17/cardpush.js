// cardpush: copy files onto the TS17's SD card through the player, until USB works.
//   node cardpush.js LOCAL CARDPATH [LOCAL CARDPATH ...]   (LOCAL: a file or a folder)
//   node cardpush.js --clear                               (remove a leftover bundle)
// Each round flashes the Rockbox image plus a bundle of files into the unused end of
// fw0_sys (NOR 0x100000-0x1bafff), boots, and Rockbox (push-ts17.c) writes them to the
// card, reads them back, compares CRCs, and returns to download mode. Files already on
// the card are left alone; big files go in chunks over several rounds. Needs the card's
// /allow-sd-writes.txt (the write gate). The bundle is cleared at the end.
// Player in download mode, USB connected. Our own code; no dependencies.
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { execFileSync } = require('child_process');

const LARK = path.join(__dirname, 'lark.exe');
const IMAGE = path.join(__dirname, '..', '..', 'build', 'ts17', 'rockbox-ts17.bin');
const WORK = path.join(__dirname, '..', 're', 'cardpush-round.bin');
const IMAGE_NOR = 0x15000, BUNDLE_NOR = 0x100000, END_NOR = 0x1bb000;
const CAPACITY = END_NOR - BUNDLE_NOR - 4;      // room for the terminator
const MAGIC = 0x53505354;                       // "TSPS"
const HEADER = 24;
const al4 = n => (n + 3) & ~3;

function lark(...args) {
  return execFileSync(LARK, args, { encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] });
}
const present = () => /10d6:10d6: present/.test(lark('list'));
const sleep = ms => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms);

function listFiles(local, card) {
  const st = fs.statSync(local);
  if (!st.isDirectory()) return [{ local, card }];
  return fs.readdirSync(local).sort().flatMap(n => listFiles(path.join(local, n), card.replace(/\/$/, '') + '/' + n));
}

// Entries (whole files or chunks), packed into bundles of at most CAPACITY bytes
function plan(files) {
  const bundles = [[]];
  let room = CAPACITY;
  for (const f of files) {
    const data = fs.readFileSync(f.local);
    const name = Buffer.from(f.card, 'utf8');
    if (name.length >= 260) throw new Error('path too long: ' + f.card);
    let off = 0;
    do {
      const fixed = HEADER + al4(name.length);
      if (room < fixed + 4096 && room < fixed + al4(data.length - off)) { bundles.push([]); room = CAPACITY; }
      const n = Math.min(data.length - off, (room - fixed) & ~3);
      bundles[bundles.length - 1].push({ card: f.card, name, data: data.subarray(off, off + n), offset: off, total: data.length });
      room -= fixed + al4(n);
      off += n;
    } while (off < data.length);
  }
  return bundles.filter(b => b.length);
}

function bundleBytes(entries) {
  const parts = [];
  for (const e of entries) {
    const h = Buffer.alloc(HEADER);
    h.writeUInt32LE(MAGIC, 0); h.writeUInt32LE(e.name.length, 4); h.writeUInt32LE(e.data.length, 8);
    h.writeUInt32LE(zlib.crc32(e.data) >>> 0, 12); h.writeUInt32LE(e.offset, 16); h.writeUInt32LE(e.total, 20);
    parts.push(h, e.name, Buffer.alloc(al4(e.name.length) - e.name.length),
               e.data, Buffer.alloc(al4(e.data.length) - e.data.length));
  }
  parts.push(Buffer.alloc(4));                  // terminator
  return Buffer.concat(parts);
}

function flashWith(bundle) {
  const image = fs.readFileSync(IMAGE);
  if (IMAGE_NOR + image.length > BUNDLE_NOR) throw new Error('the core image has grown into the bundle area');
  const out = Buffer.alloc(BUNDLE_NOR - IMAGE_NOR + bundle.length, 0xff);
  image.copy(out, 0);
  bundle.copy(out, BUNDLE_NOR - IMAGE_NOR);
  fs.writeFileSync(WORK, out);
  process.stdout.write(lark('nor-image', WORK).trim().split('\n').pop() + '\n');
}

function report() {
  const dump = lark('peek', '0x01143000', '0x160');
  const b = [];
  for (const line of dump.split(/\r?\n/)) {
    const m = line.match(/^[0-9a-f]{8}  ((?:[0-9a-f]{2} ?)+)/);
    if (m) for (const x of m[1].trim().split(' ')) b.push(parseInt(x, 16));
  }
  const w = i => (b[4 * i] | b[4 * i + 1] << 8 | b[4 * i + 2] << 16 | b[4 * i + 3] << 24) >>> 0;
  return { magic: w(0), fault: w(2) === 0x21544c46, gate: w(83), selftest: w(82),
           ok: w(85), skipped: w(86) >>> 16, failed: w(86) & 0xffff, bytes: w(87) };
}

function runRound(i, n, entries) {
  const bundle = bundleBytes(entries);
  console.log(`round ${i + 1}/${n}: ${entries.length} entries, ${(bundle.length / 1024).toFixed(0)} KiB`);
  flashWith(bundle);
  lark('zero', '0x01143000', '0x160');
  lark('boot');
  const t0 = Date.now();
  sleep(3000);
  while (!present()) {
    if (Date.now() - t0 > 240000) throw new Error('the player did not come back to download mode in 4 minutes');
    sleep(2000);
  }
  sleep(1500);
  const r = report();
  const secs = ((Date.now() - t0) / 1000).toFixed(0);
  if (r.magic !== 0x31584252) throw new Error('no Rockbox report (did it boot?)');
  if (r.fault) throw new Error('Rockbox faulted; see `node report.js`');
  if (r.failed === 0xffff) throw new Error('writes are not allowed on this card (no /allow-sd-writes.txt, or the write self-test failed)');
  console.log(`  ${r.ok} written (${(r.bytes / 1024).toFixed(0)} KiB), ${r.skipped} already there, ${r.failed} failed, ${secs} s`);
  if (r.failed || r.ok + r.skipped !== entries.length)
    throw new Error(`round ${i + 1} incomplete: ${entries.length} entries sent`);
}

function clear() {
  console.log('clearing the bundle');
  flashWith(Buffer.alloc(4));                   // a zero word at the bundle's start
}

const args = process.argv.slice(2);
if (!present()) { console.error('player not in download mode'); process.exit(1); }
if (args[0] === '--clear') { clear(); process.exit(0); }
if (args.length < 2 || args.length % 2) {
  console.error('usage: node cardpush.js LOCAL CARDPATH [LOCAL CARDPATH ...] | --clear');
  process.exit(2);
}
const files = [];
for (let i = 0; i < args.length; i += 2) {
  if (!args[i + 1].startsWith('/')) { console.error('card paths start with /'); process.exit(2); }
  files.push(...listFiles(args[i], args[i + 1]));
}
const total = files.reduce((s, f) => s + fs.statSync(f.local).size, 0);
const bundles = plan(files);
console.log(`${files.length} files, ${(total / 1048576).toFixed(1)} MiB, ${bundles.length} rounds`);
try {
  bundles.forEach((b, i) => runRound(i, bundles.length, b));
  clear();
  console.log('done');
} catch (e) {
  console.error('STOPPED: ' + e.message);
  try { clear(); } catch (e2) { console.error('and the bundle could not be cleared: ' + e2.message); }
  process.exit(1);
}
