// report FILE: decode the Rockbox bring-up report block (0x01143000, 96 words) from
// `lark peek 0x01143000 0x180` output. Layout: docs/rockbox-port.md. No dependencies.
const fs = require('fs');
const bytes = [];
for (const line of fs.readFileSync(process.argv[2], 'utf8').split(/\r?\n/)) {
  const m = line.match(/^[0-9a-f]{8}  ((?:[0-9a-f]{2} ?)+)/);
  if (m) for (const b of m[1].trim().split(' ')) bytes.push(parseInt(b, 16));
}
const w = i => (bytes[4 * i] | bytes[4 * i + 1] << 8 | bytes[4 * i + 2] << 16 | bytes[4 * i + 3] << 24) >>> 0;
const hex = (v, n = 8) => '0x' + v.toString(16).padStart(n, '0');
const ascii = v => String.fromCharCode(v & 255, v >> 8 & 255, v >> 16 & 255, v >>> 24);
const names = { 0x01: 'UP (M)', 0x02: 'DOWN (Back)', 0x04: 'LEFT (previous)', 0x08: 'RIGHT (next)',
  0x10: 'SELECT (play/pause)', 0x20: 'VOL_UP', 0x40: 'VOL_DOWN', 0x80: 'POWER (on/off)' };
const keys = b => b === 0 ? 'none' : Object.keys(names).filter(k => b & k).map(k => names[k]).join('+');

console.log(`magic ${ascii(w(0))}, tick ${w(1)} (${(w(1) / 100).toFixed(1)} s), stage ${w(12)}, boot token ${hex(w(9))}`);
console.log(w(2) === 0x21544c46
  ? `FAULT: CFSR ${hex(w(3))} HFSR ${hex(w(4))} BFAR ${hex(w(5))} PC ${hex(w(6))} LR ${hex(w(7))} IPSR ${w(8)}`
  : 'no fault');
console.log(`RAM check: data copy ${hex(w(10))}, pattern errors ${w(11)}`);
console.log(`GPIO27 CTL ${hex(w(13) >>> 16, 4)} -> ${hex(w(13) & 0xffff, 4)}; keys seen: ${keys(w(14))}; ${w(15)} changes`);
if (bytes.length >= 4 * 59) {
  const e = v => v === 0 ? '0' : v >>> 31 ? `SD_STATE ${hex(v & 0x7fffffff)}` : v & 0x40000000 ? `timeout at ${v & 0xff}` : hex(v);
  console.log(`SD: init step ${w(48)}${w(48) === 100 ? ' (ready)' : ''}, error ${e(w(49))}; OCR ${hex(w(50))}, RCA ${w(51) >>> 16}, ` +
    `${w(52)} sectors (${(w(52) / 2 / 1024 / 1024).toFixed(2)} GiB)`);
  console.log(`SD: ${w(53)} reads, ${w(54)} sectors read, ${w(55)} failed; last error ${e(w(56))} at LBA ${w(57)}`);
  if (bytes.length >= 4 * 85) {
    const gate = ['closed (no /allow-sd-writes.txt): writes dropped', 'OPEN: writes go to the card', 'file there but the write self-test failed: writes dropped', 'none (everyday build): writes always on', 'OPEN by the test build (TS17_DEV_WRITES): writes go to the card'][w(83)] || 'gate ' + w(83);
    console.log(`SD writes: gate ${gate}; ${w(58)} write calls, ${w(80)} sectors written, ${w(74)} sectors dropped, ${w(81)} failed (last error ${e(w(84))}), last LBA ${w(75)}`);
    const t = w(82), tf = t & 0xffff;
    const tn = ['MBR not as expected', 'test sectors not zeros', 'single write failed', 'single read back wrong', 'multiple write failed', 'multiple read back wrong', 'restoring zeros failed', 'zeros read back wrong', 'a read failed'];
    console.log(t >>> 16 === 0x5e2f ? `SD write self-test (LBA 16..18): ${tf === 0 ? 'pass' : (tf & 3) && !(tf & ~3) ? 'not run: ' + tn.filter((x, i) => tf & 1 << i).join(', ') : 'FAIL: ' + tn.filter((x, i) => tf & 1 << i).join(', ')}` : 'SD write self-test: did not run');
  } else {
    console.log(`SD: ${w(58)} writes dropped` + (w(74) ? ` (${w(74)} sectors, last at LBA ${w(75)})` : '') + ', none written to the card');
  }
}
if (bytes.length >= 4 * 64) {
  if (w(59) >>> 16 === 0x5e1f) {
    const f = w(59) & 0xffff;
    const fails = ['aligned 8-sector read failed', 'unaligned 8-sector read failed', 'a single read failed',
      'aligned 8-sector read != single reads', 'unaligned 8-sector read != single reads'].filter((_, i) => f >> i & 1);
    // the same 8 sectors (LBA 64..71) as read from download mode by ramtest/sd.c
    const ref = require('path').join(__dirname, '../re/sdtest-m4-data.bin');
    let match = '';
    if (fs.existsSync(ref)) {
      let h = 2166136261;
      for (const b of fs.readFileSync(ref)) h = Math.imul(h ^ b, 16777619) >>> 0;
      match = h === w(60) ? ', matches the download-mode read' : `, download-mode read hashes ${hex(h)}: DIFFERENT`;
    }
    console.log(`SD self-test (LBA 64..71; its 10 reads / 24 sectors are in the counts above): ` +
      `${fails.length ? 'FAILED: ' + fails.join(', ') : 'pass'}; hash ${hex(w(60))}${match}`);
  } else {
    console.log('SD self-test: did not run');
  }
  console.log(`ladder: lowest ${hex(w(61) >>> 16, 4)}, highest ${hex(w(61) & 0xffff, 4)}, last ${hex(w(62), 4)} (no key ~0x3190); ` +
    `last key change at ${(w(63) / 100).toFixed(1)} s`);
}
if (bytes.length >= 4 * 72) {
  const st = w(64) & 0xffff, f = w(64) >>> 16;
  console.log(`audio: init step ${st}${st === 100 ? ' (ready)' : ''}${f ? ', timed out at step ' + f : ''}; headphones ${w(70) ? 'out' : 'in'}; ` +
    `${w(65)} plays, ${w(71)} stops, ${w(66)} DMA interrupts, ${w(67)} bytes (${(w(67) / 4 / 44100).toFixed(1)} s at 44.1 kHz), ran dry ${w(68)}x, last rate ${w(69)}`);
  const cb = v => ((v << 16 >> 16) / 10).toFixed(1);
  if (w(66)) console.log(`audio DMA: DAC buffer 'empty' flag at ${w(76)} of the done interrupts; most room seen ${w(77)} of 2048 (2048 = empty); longest gap between buffers ${(w(78) / 1000).toFixed(1)} ms (23.2 at 44.1 kHz); longest in the interrupt ${(w(79) / 1000).toFixed(2)} ms`);
  if (w(72) || w(73)) console.log(`audio volume: asked ${cb(w(72) >>> 16)} / ${cb(w(72) & 0xffff)} dB; DAC levels at init ${hex(w(73) >> 8 & 255, 2)} / ${hex(w(73) & 255, 2)} (0xbf = 0 dB, 0.375 dB steps)`);
}
// key log: the last 32 changes, a ring (change n at 16 + n % 32); ticks are
// 16 bits, so times wrap every 655.36 s
if (w(15) > 32) console.log(`key log: the last 32 of ${w(15)} changes (times mod 655.36 s)`);
if (bytes.length >= 4 * 95 && w(92)) console.log(`ladder odd readings (near no key level): ${w(92)}, ${w(94)} of them right after another; last ${hex(w(93) >>> 16, 4)} at tick ${w(93) & 0xffff} (mod 655.36 s)`);
for (let k = 0, n = w(15); k < Math.min(n, 32); k++) {
  const e = w(16 + (n > 32 ? (n + k) % 32 : k));
  console.log(`  ${((e >>> 16) / 100).toFixed(2).padStart(7)} s  ${keys(e >> 8 & 255).padEnd(22)} ladder ~${hex((e & 255) << 6, 4)}`);
}
if (bytes.length >= 4 * 92 && w(88)) console.log(`UI font at the dev return: ${w(88) >>> 16} px high, max width ${w(88) & 0xffff}, chars ${w(89)}..${w(89) + w(90) - 1}${w(91) ? " (the built-in font)" : " (from the card)"}`);
// USB (usb-drv-lark.c): words 96..111; read 0x200 bytes to see them
if (bytes.length >= 4 * 112 && w(96) >>> 16 === 0x5553) {
  const st = w(96), bits = [[1, 'on'], [2, 'connected'], [4, 'configured'], [8, 'high speed']].filter(([b]) => st & b).map(([, n]) => n);
  const s0 = w(99);
  console.log(`USB: ${bits.join(', ') || 'off'}; ${w(109)} starts, ${w(97)} bus resets (USBCS ${hex(w(105), 2)} at the last), ` +
    `${w(98)} control requests (last ${hex(s0 & 255, 2)} ${hex(s0 >> 8 & 255, 2)} value ${hex(s0 >>> 16, 4)}), ${w(107)} stalls; DMA transfers: ${w(100) & 0xffff} in, ${w(100) >>> 16} out`);
  console.log(`USB: ${w(101)} packets in, ${w(102)} packets out, ${w(103)} transfers done, ${w(104)} cancelled or failed, ` +
    `${w(108)} stray packets, ${w(106)} interrupts${w(110) ? ', last error ' + hex(w(110)) : ''}`);
}
// transfer timing (lark-time.h): words 112..119
if (bytes.length >= 4 * 120 && (w(113) || w(117) || w(119))) {
  const rate = (b, us) => us ? `${(b / us).toFixed(2)} MB/s` : '-';
  console.log(`timing: SD reads ${w(113)} sectors in ${(w(112) / 1e6).toFixed(2)} s (${rate(w(113) * 512, w(112))}), ` +
    `writes ${w(115)} sectors in ${(w(114) / 1e6).toFixed(2)} s (${rate(w(115) * 512, w(114))})`);
  console.log(`timing: USB data in ${(w(117) / 1048576).toFixed(1)} MiB in ${(w(116) / 1e6).toFixed(2)} s (${rate(w(117), w(116))}), ` +
    `out ${(w(119) / 1048576).toFixed(1)} MiB in ${(w(118) / 1e6).toFixed(2)} s (${rate(w(119), w(118))})`);
}
// SD clock and DMA (sd-ts17.c): words 120..126
if (bytes.length >= 4 * 127 && w(120)) {
  console.log(`SD clock: ${w(120) & 0xffff} kHz${w(120) >>> 31 ? ', high speed' : ''}`);
}
if (bytes.length >= 4 * 127 && w(121) >>> 20 === 0xd3a) {
  const d = w(121), f = d & 0xff;
  const fl = [[1, 'read without DMA failed'], [2, 'DMA read to main RAM failed'], [4, 'it differed'],
    [8, 'DMA read to SRAM failed'], [16, 'it differed']].filter(([b]) => f & b).map(([, n]) => n);
  console.log(`SD DMA check: ${fl.length ? fl.join(', ') : 'pass'}; reads by DMA ${d & 0x100 ? 'on' : 'off'}, writes ${d & 0x200 ? 'on' : 'off'}` +
    `${d & 0x400 ? '; turned OFF after a DMA that never finished' : ''}`);
  const t = w(122);
  if (t >>> 16 === 0x5e3f) {
    const tf = [[1, 'write failed'], [2, 'read back wrong'], [4, 'restoring failed'], [8, 'zeros read back wrong'],
      [256, 'a read failed'], [512, 'not run']].filter(([b]) => t & b).map(([, n]) => n);
    console.log(`SD DMA write test (LBA 16..18): ${tf.length ? tf.join(', ') : 'pass'}`);
  }
  console.log(`SD DMA: ${w(123)} transfers by DMA, ${w(125)} without${w(124) ? `; last DMA error ${hex(w(124))}` : ''}` +
    `${w(126) ? ` (SD_STATE ${hex(w(126))} when it stopped)` : ''}`);
  if (w(127)) console.log(`SD busy (card programming after writes): ${(w(127) / 1e6).toFixed(2)} s`);
}
// clock (lark/rtc-lark.c): [85] 8 Hz counter at boot, [86] RC oscillator Hz,
// [87] 0xc10c0000 | flags, [95] seconds since the anchor
if (bytes.length >= 4 * 96 && w(87) >>> 16 === 0xc10c) {
  const f = w(87) & 0xffff, c = w(85);
  const fl = [[1, 'anchor file read'], [2, 'anchor valid'], [4, 'counter was running at boot'], [8, 'clock set from the anchor'],
    [16, 'anchor written'], [32, 'counter read timed out']].filter(([b]) => f & b).map(([, n]) => n);
  console.log(`clock: ${fl.join(', ') || 'no anchor'}; 8 Hz counter at boot ${c & 0x3ffffff} (${c >>> 26 & 1 ? 'on' : 'OFF'}, ` +
    `${((c & 0x3ffffff) / 8 / 3600).toFixed(2)} h of counting); RC oscillator ${w(86) || '-'} Hz; ${w(95)} s since the anchor`);
}
