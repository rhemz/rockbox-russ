// audioreport FILE: decode ramtest/audio.c results from `lark peek 0x0107d000 0x100`.
const fs = require('fs');
const bytes = [];
for (const line of fs.readFileSync(process.argv[2], 'utf8').split(/\r?\n/)) {
  const m = line.match(/^[0-9a-f]{8}  ((?:[0-9a-f]{2} ?)+)/);
  if (m) for (const b of m[1].trim().split(' ')) bytes.push(parseInt(b, 16));
}
const w = i => (bytes[4 * i] | bytes[4 * i + 1] << 8 | bytes[4 * i + 2] << 16 | bytes[4 * i + 3] << 24) >>> 0;
const h = v => '0x' + v.toString(16).padStart(8, '0');
const regs = (name, i) => console.log(`${name}: DIGCTL ${h(w(i))} FIFOCTL ${h(w(i + 1))} STAT ${h(w(i + 2))} PCMBUF_STAT ${h(w(i + 3))}\n    VOL_L ${h(w(i + 4))} VOL_R ${h(w(i + 5))} ANALOG0 ${h(w(i + 6))} ANALOG1 ${h(w(i + 7))}`);
console.log(`magic ${String.fromCharCode(w(0) & 255, w(0) >> 8 & 255, w(0) >> 16 & 255, w(0) >>> 24)}, step ${w(1)}, err ${h(w(2))}, earphone detect GPIO63 = ${w(3)}`);
console.log(`before: AVDDLDO ${h(w(4))} PLL0 ${h(w(5))} DACCLK ${h(w(6))} DEVCLKEN1 ${h(w(7))} MRCR1 ${h(w(8))} VREF ${h(w(9))} DIGCTL ${h(w(10))} FIFOCTL ${h(w(11))}`);
console.log(`reference after power-up ${h(w(12))}; anti-pop took ${w(13)} ticks`);
regs('after anti-pop', 14);
regs('after playback set-up', 22);
const fr = w(30), tk = w(31);
console.log(`rate: ${fr} frames in ${tk} ticks = ${fr ? (tk / fr).toFixed(1) : '-'} ticks/frame` +
  (fr ? ` (48 kHz if the core runs at ${(tk / fr * 48000 / 1e6).toFixed(1)} MHz)` : '') + `; ${w(32)} waits; PCM buffer free ${w(33)}..${w(34)}`);
if (w(35)) console.log(`tone: ${w(35)} frames in ${w(36)} ticks = ${(w(36) / w(35)).toFixed(1)} ticks/frame`);
regs('end', 37);
if (w(45)) console.log(`single words: ${w(45)} in ${w(46)} ticks = ${(w(46) / w(45)).toFixed(1)} ticks/word (2000 = one word per frame, 1000 = one per sample)`);
if (w(47) || w(50)) console.log(`DMA: ${w(47)} bytes in ${w(48)} ticks = ${(w(48) / (w(47) / 4)).toFixed(1)} ticks/word; CTL ${h(w(49))}; err ${h(w(50))} pending ${h(w(51))}`);
