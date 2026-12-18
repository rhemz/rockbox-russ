// usbtest FILE: decode the USB RAM test's log (ramtest/usb.c, 0x0106f000, 256 words)
// from `lark peek 0x0106f000 0x400` output. Also:
//   node usbtest.js --disk OUT     the 48 KiB FAT12 image the test serves (`lark put OUT 0x01070000`)
//   node usbtest.js --pattern OUT  its PATTERN.BIN, to compare with the copy read from the drive
const fs = require('fs');
const PAT = 64;                 // PATTERN.BIN sectors (80 before 2026-12-16 18:30)

function pattern() {
  const b = Buffer.alloc(PAT * 512);
  for (let k = 0; k < PAT; k++)
    for (let i = 0; i < 128; i++)
      b.writeUInt32LE(Number((BigInt(k * 128 + i) * 2654435761n) & 0xffffffffn), (k * 128 + i) * 4);
  return b;
}

// FAT12 without a partition table, 96 sectors: boot sector, one FAT, a 16-entry root
// directory (LBA 2), then one sector per cluster (cluster 2 = LBA 3).
function disk() {
  const d = Buffer.alloc(96 * 512);
  d.set([0xeb, 0x3c, 0x90]); d.write('MSDOS5.0', 3, 'latin1');
  d.writeUInt16LE(512, 11); d[13] = 1; d.writeUInt16LE(1, 14); d[16] = 1; d.writeUInt16LE(16, 17);
  d.writeUInt16LE(96, 19); d[21] = 0xf8; d.writeUInt16LE(1, 22); d.writeUInt16LE(1, 24); d.writeUInt16LE(1, 26);
  d[36] = 0x80; d[38] = 0x29; d.writeUInt32LE(0x17122026, 39);
  d.write('TS17 USB   ', 43, 'latin1'); d.write('FAT12   ', 54, 'latin1'); d[510] = 0x55; d[511] = 0xaa;
  const fat = (n, v) => {
    const o = 512 + (n * 3 >> 1);
    if (n & 1) { d[o] = d[o] & 0x0f | (v << 4 & 0xf0); d[o + 1] = v >> 4; }
    else { d[o] = v & 0xff; d[o + 1] = d[o + 1] & 0xf0 | v >> 8 & 0x0f; }
  };
  fat(0, 0xff8); fat(1, 0xfff); fat(2, 0xfff);
  for (let k = 0; k < PAT; k++) fat(3 + k, k + 1 < PAT ? 4 + k : 0xfff);
  const entry = (i, name, attr, cluster, size) => {
    const o = 1024 + 32 * i;
    d.write(name, o, 'latin1'); d[o + 11] = attr;
    for (const [off, v] of [[14, 0x6000], [16, 0x5d90], [18, 0x5d90], [22, 0x6000], [24, 0x5d90], [26, cluster]]) d.writeUInt16LE(v, o + off);
    d.writeUInt32LE(size, o + 28);
  };
  const readme = "This drive is the TS17's own memory, served over USB by a test\r\n" +
    "program for the Rockbox port (USB step 1). It disappears by itself\r\n" +
    "after a minute and the player goes back to download mode.\r\n";
  entry(0, 'TS17 USB   ', 0x08, 0, 0);
  entry(1, 'README  TXT', 0x01, 2, readme.length);
  entry(2, 'PATTERN BIN', 0x01, 3, PAT * 512);
  d.write(readme, 3 * 512, 'latin1');
  pattern().copy(d, 4 * 512);
  return d;
}

if (process.argv[2] === '--pattern') { fs.writeFileSync(process.argv[3], pattern()); process.exit(0); }
if (process.argv[2] === '--disk') { fs.writeFileSync(process.argv[3], disk()); process.exit(0); }

const bytes = [];
for (const line of fs.readFileSync(process.argv[2], 'utf8').split(/\r?\n/)) {
  const m = line.match(/^[0-9a-f]{8}  ((?:[0-9a-f]{2} ?)+)/);
  if (m) for (const b of m[1].trim().split(' ')) bytes.push(parseInt(b, 16));
}
const w = i => (bytes[4 * i] | bytes[4 * i + 1] << 8 | bytes[4 * i + 2] << 16 | bytes[4 * i + 3] << 24) >>> 0;
const hex = (v, n = 8) => '0x' + v.toString(16).padStart(n, '0');
const L = {};
['MAGIC', 'STEP', 'ERR', 'MS', 'DMA_OUTS', 'DMA_INS', 'DMA_ERR', 'DMA_LEFT', 'S8', 'S9',
 'S10', 'S11', 'PHY_WAIT', 'OTG_CONNECT', 'RESETS', 'HS', 'SUSPENDS', 'SETUPS',
 'EP0_STALLS', 'ADDRESS', 'CONFIG', 'SPEED', 'CBWS', 'BAD_CBW', 'READS', 'SECTORS', 'READ_MS', 'WRITES',
 'UNKNOWN', 'LAST_UNKNOWN', 'TIMEOUTS', 'ABORTS', 'WRITE_MS', 'S33', 'S34', 'S35', 'DMA_STAGE',
 'FINAL_USBCS', 'FINAL_OTG', 'EVENTS', 'BULK_STALLS', 'CSWS', 'SECONDS',
 'SUBSTEP', 'FAULT_PC', 'FAULT_LR', 'CFSR', 'HFSR', 'BFAR', 'MODE'].forEach((n, i) => L[n] = w(i));
const DREGS = 50;

if (L.MAGIC !== 0x31425355) { console.log(`no USB test log here (magic ${hex(L.MAGIC)})`); process.exit(1); }
const steps = { 1: 'logged the state before', 2: 'built the disk', 3: 'left the bus (download mode gone)',
  5: 'controller on', 6: 'connected, serving', 100: 'finished, reset to download mode' };
const subs = { 1: 'D+/D- held', 2: 'reset 11 pulsed', 3: 'reset 10 pulsed', 4: 'PHY powered', 5: 'PHY ready',
  6: 'PHY registers written', 7: 'OTG interrupt on', 8: 'controller ready, off the bus' };
console.log(`step ${L.STEP} (${steps[L.STEP] || '?'}), controller start-up ${L.SUBSTEP} (${subs[L.SUBSTEP] || '-'}), ` +
  `ran ${(L.MS / 1000).toFixed(1)} s of ${L.SECONDS} s`);
if (L.ERR === 1) console.log('ERROR: no disk image at 0x01070000 (lark put it there first); download mode left alone');
if (L.ERR === 0xfa017) console.log(`FAULT: PC ${hex(L.FAULT_PC)} LR ${hex(L.FAULT_LR)} CFSR ${hex(L.CFSR)} HFSR ${hex(L.HFSR)} BFAR ${hex(L.BFAR)}`);
console.log(`PHY busy wait: ${L.PHY_WAIT >>> 31 ? 'STILL BUSY after ' : ''}${L.PHY_WAIT & 0xffff} ms`);
console.log(`bus: ${L.RESETS} resets, ${L.HS} high-speed, ${L.SUSPENDS} suspends; address ${L.ADDRESS}, configuration ${L.CONFIG}, ` +
  `speed at configuration: ${L.CONFIG ? (L.SPEED & 2 ? 'high (512-byte packets)' : 'full (64-byte packets)') : '-'} (USBCS ${hex(L.SPEED, 2)})`);
console.log(`control: ${L.SETUPS} requests, ${L.EP0_STALLS} stalled`);
console.log(`storage: ${L.CBWS} commands, ${L.BAD_CBW} bad, ${L.CSWS} status replies, ${L.BULK_STALLS} bulk stalls; ` +
  `${L.READS} reads, ${L.SECTORS} sectors (${(L.SECTORS / 2).toFixed(1)} KiB) in ${L.READ_MS} ms` +
  (L.READ_MS ? ` (${(L.SECTORS * 512 / L.READ_MS / 1000).toFixed(2)} MB/s)` : '') +
  `; ${L.WRITES} sectors written; ${L.UNKNOWN} unknown commands (last ${hex(L.LAST_UNKNOWN, 2)})`);
console.log(`arguments as passed: a0 ${hex(w(62))}, a1 ${hex(w(63))}`);
console.log(`mode ${L.MODE}: READ(10) data by ${L.MODE & 2 ? 'DMA' : 'CPU'}, WRITE(10) data by ${L.MODE & 1 ? (L.MODE & 4 ? 'DMA (byte-wise)' : 'DMA (32-bit)') : 'CPU'}; ` +
  `${L.WRITES} sectors written in ${L.WRITE_MS} ms` + (L.WRITE_MS ? ` (${(L.WRITES * 512 / L.WRITE_MS / 1000).toFixed(2)} MB/s)` : ''));
console.log(`DMA: ${L.DMA_INS} IN transfers, ${L.DMA_OUTS} OUT transfers; stage ${L.DMA_STAGE}` + (L.DMA_ERR ? `; FAILED: CTL ${hex(L.DMA_ERR)} with ${L.DMA_LEFT} bytes left` : ''));
if (w(DREGS) || w(DREGS + 1)) console.log(`after the last DMA: +0x400 ${hex(w(DREGS))}; +0x430.. ` + [1,2,3,4,5,6,7,8].map(i => hex(w(DREGS + i))).join(' '));
console.log(`waits: ${L.TIMEOUTS} timeouts, ${L.ABORTS} aborted by reset or SETUP; at the end USBCS ${hex(L.FINAL_USBCS, 2)}, OTG state ${L.FINAL_OTG}`);

const req = { '8006': 'GET_DESCRIPTOR', '0005': 'SET_ADDRESS', '0009': 'SET_CONFIGURATION', '8008': 'GET_CONFIGURATION',
  '8000': 'GET_STATUS', '8100': 'GET_STATUS(if)', '8200': 'GET_STATUS(ep)', '0201': 'CLEAR_FEATURE(ep)', '0203': 'SET_FEATURE(ep)',
  '010b': 'SET_INTERFACE', '810a': 'GET_INTERFACE', 'a1fe': 'GET_MAX_LUN', '21ff': 'MASS_STORAGE_RESET' };
const dtype = { 1: 'device', 2: 'configuration', 3: 'string', 6: 'qualifier', 7: 'other-speed', 0xf: 'BOS' };
const nset = Math.min(L.SETUPS, 32);
console.log(`\nlast ${nset} control requests (type req value index length):`);
for (let j = L.SETUPS - nset; j < L.SETUPS; j++) {
  const a = w(64 + 2 * (j % 32)), b = w(64 + 2 * (j % 32) + 1);
  const t = a & 255, r = a >> 8 & 255, v = a >>> 16, ix = b & 0xffff, ln = b >>> 16;
  const key = t.toString(16).padStart(2, '0') + r.toString(16).padStart(2, '0');
  let what = req[key] || '?';
  if (key === '8006') what += ` ${dtype[v >> 8] || 'type ' + (v >> 8)} ${v & 255}`;
  console.log(`  ${hex(t, 2)} ${hex(r, 2)} ${hex(v, 4)} ${hex(ix, 4)} ${String(ln).padStart(4)}  ${what}`);
}

const ops = { 0x00: 'TEST UNIT READY', 0x03: 'REQUEST SENSE', 0x12: 'INQUIRY', 0x1a: 'MODE SENSE(6)', 0x1b: 'START STOP',
  0x1e: 'PREVENT ALLOW', 0x23: 'READ FORMAT CAPACITIES', 0x25: 'READ CAPACITY', 0x28: 'READ(10)', 0x2a: 'WRITE(10)',
  0x2f: 'VERIFY', 0x35: 'SYNC CACHE', 0x5a: 'MODE SENSE(10)', 0x9e: 'READ CAPACITY(16)', 0xa0: 'REPORT LUNS', 0x4a: 'GET EVENT STATUS' };
const nops = Math.min(L.CBWS, 64);
console.log(`\nlast ${nops} storage commands:`);
const line = [];
for (let j = L.CBWS - nops; j < L.CBWS; j++) {
  const v = w(128 + j % 64), op = v & 255;
  line.push((ops[op] || hex(op, 2)) + (op === 0x28 || op === 0x2a ? ` ${v >>> 16}+${v >> 8 & 255}` : ''));
}
for (let i = 0; i < line.length; i += 6) console.log('  ' + line.slice(i, i + 6).join(', '));

const evn = ['', 'bus reset', 'high speed', 'suspend', 'configuration', 'OTG state', 'connect', 'address', 'mass storage reset',
  'clear halt', 'wait aborted', 'wait timed out', 'bulk stall', 'end'];
const nev = Math.min(L.EVENTS, 64);
console.log(`\nlast ${nev} events (ms mod 65.536 s):`);
for (let j = L.EVENTS - nev; j < L.EVENTS; j++) {
  const v = w(192 + j % 64);
  console.log(`  ${String(v & 0xffff).padStart(5)} ms  ${evn[v >>> 24] || 'event ' + (v >>> 24)} ${hex(v >> 16 & 255, 2)}`);
}
