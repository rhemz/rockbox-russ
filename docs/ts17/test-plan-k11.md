# k11 test plan: USB write timing and the USB RAM test

Writing to the player is the slow direction: 3.3-3.5 MB/s on k9/k10,
against 5-5.5 on k8. The faster way, USB OUT by DMA, corrupted a card on
2026-12-16 and has been off since. Your rule: it reaches a real card only
after a RAM test has reproduced that fault. You agreed (2026-12-18) that
a Rockbox image serving a RAM disk, with card writes blocked, counts as
that RAM test. This plan does two things:

1. **The USB RAM test** (a test image, not k11): it tries to reproduce
   the old fault and then tries the candidate fixes, with nothing at
   stake. OUT DMA exists only in this image.
2. **k11 itself**: k10 plus timing counters that show where a write's
   time goes (the USB side against the card side). Its behaviour is
   k10's. The counters decide what to fix first.

Images (built from this branch, 2026-12-18):

| Image | File (`rea\build\...`) | sha256 |
|---|---|---|
| RAM test | `russ-ts17-ramtest\rockbox-ts17-russ-k11-ramtest.bin` | `9195e58d...5dce99226` (tested; the first, `e17b34c1...`, panicked: see Results) |
| k11 | `russ-ts17-k11\rockbox-ts17-russ-k11.bin` | `9b086c0b...8979c0a85` |

k11 has the same module ID as k10, so your card's `.rockbox` stays as it
is. The RAM test image has a different one: it can't play music, and the
test doesn't need it to.

## Part 1: the USB RAM test (about an hour, mostly hands-off)

What the image does differently:

- Over USB the PC sees a 1 MiB RAM disk called **TS17RAMTEST**, not your
  card. The card isn't visible to the PC at all.
- **It never writes the card.** The card driver drops every write in
  this image and reports it done, so nothing on the player sticks while
  it runs: settings, resume point, clock file. (Refusing them instead
  made the file system panic when USB connected; seen 2026-12-18.)
- The PC writes test data to the RAM disk. The player checks every
  sector as it arrives and records the USB transfer that brought it.
  The PC reads everything back and compares it too.
- The PC chooses how the player receives (the CPU as today, or one of
  several DMA variants) through a control file on the RAM disk. One
  flash covers all the runs.

Steps:

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark). Tell Claude "it's in download
   mode". Claude runs, from the main checkout's `tools\ts17`:
   `bash flashwatch.sh .../russ-ts17-ramtest/rockbox-ts17-russ-k11-ramtest.bin`
   (image only; the card isn't touched).
2. The player boots the test image. Leave it plugged in. It shows the
   USB screen and Windows shows a 1 MiB drive **TS17RAMTEST**.
   - [ ] The drive appears with CONTROL.BIN, STATS.TXT and DATA.BIN.
         If Windows offers to format it, say **no** and tell Claude.
3. Claude runs these from the PC (`usbramtest.exe`, built from
   `tools/ts17/usbramtest.cs`). You don't need to touch anything. Each
   run prints the player's STATS.TXT and a one-line result:

   | Run | Mode | Length | What it shows |
   |---|---|---|---|
   | R1 | `cpu` | 20 passes | baseline: OUT by the CPU as today; must be clean |
   | R2 | `card-load` | 20 passes | the same with the card's DMA kept busy (reads); must be clean |
   | R3 | `out-dma+reset-each+card-load` | 10 min | stock's DMA setup, the old failure's: **should fail** |
   | R4 | `out-dma+card-load` | 10 min | the old port's last try (no per-transfer reset) |
   | R5 | `out-dma` | 10 min | the same without the card's DMA: does the fault need it? |
   | R6 | `out-dma+uncached+card-load` | 10 min | fix A: DMA around the PSRAM cache, as upstream's drivers |
   | R7 | `out-dma+drain-first+card-load` | 10 min | fix B: packets already waiting taken by the CPU first |
   | R8 | `out-dma+uncached+drain-first+card-load` | 10 min | A and B together |
   | R9 | `out-dma+bytewise+card-load` | 10 min | the boot ROM's byte-wise DMA |
   | R10 | `in-no-commit` | 5 passes | does the DMA see the cache when *reading* PSRAM? |

   Write speeds in this test are the USB side alone, since a RAM disk
   costs next to nothing.

   If a DMA run hangs, Windows resets the drive after about 20-30 s and
   the run stops. That counts as a finding, not a failure of the test.
   If the player powers off (a release build does that on a crash), tell
   Claude, power it on (on/off), plug it back in, and the runs carry on.
4. When the runs are done: download mode again (step 1), and Claude
   flashes k11 (part 2).

What counts as a result:

- R1 and R2 must be clean (0 wrong sectors both ways, 0 bad CBWs). If
  not, the harness itself is wrong: stop.
- R3 or R4 must reproduce the old fault: wrong sectors on arrival, bad
  CBWs or a hang. If neither does, the harness is missing a condition,
  and OUT DMA stays off without further runs.
- A fix counts only when its run is clean where R3/R4 failed. Then a
  longer run of it (an hour or more) comes next, in a later build. It
  reaches a real card only after that, on a spare card first.

## Part 2: k11 write timing (about 10 minutes)

1. Download mode as in part 1, step 1. Claude runs `bash flashsync.sh
   .../russ-ts17-k11/rockbox-ts17-russ-k11.bin
   .../russ-ts17-k10-card/.rockbox` (same module ID: the card stays as it
   is).
2. When it's done: unplug, turn the player off (hold on/off 2 s), then
   on again.
   - [ ] k10's behaviour as before: music plays and your settings are
         there.
3. Plug it in. Claude writes a 256 MiB test file to the card,
   `E:\ts17-speed-test.bin`. The tool writes it, reads it back, compares
   every sector, and deletes it again. That's an ordinary write by the
   CPU, the same as copying a file.
4. Unplug. Main menu > System > Debug (Keep Out!) > **USB transfer
   stats** (the last item, below "Reboot to USB download mode"). Take a
   photo of the screen, or scroll with next and read out the lines.
   (play/pause clears the counters; previous leaves.) The counters are
   kept only until the player turns off, so read them before that, and
   before any other image is flashed.
   - [ ] "USB OUT data" shows transfers and a rate; "Card writes" shows
         calls, rate, and the stop and busy averages.

What the lines mean: "USB OUT data" is the USB side of each 16 KiB
piece, from the start of its receive to its end. "Card writes" is the
card side; "data alone" is the transfer without the stop command and the
card's busy time after it. If the card side is the slow one, the fix is
in the card write path and no DMA is needed. If the USB side is, OUT DMA
(once the RAM test clears it) is the fix.

## Results

### Part 1: the USB RAM test (2026-12-18, 16:06-17:30)

The first flash (`e17b34c1...`) panicked as USB connected. Rockbox
flushes what it wrote since boot; the image refused the write, and the
file system panics on a failed write ("dc_writeback_callback ... Could
not write sector"). Nothing reached the card. The image now drops card
writes and reports them done. The tested image is `9195e58d...`
(flashed 16:22, 204 of 208 sectors). Raw output of every run:
[results/usb-ramtest-2026-12-18/](results/usb-ramtest-2026-12-18/).

| Run | Mode | Result |
|---|---|---|
| R1 | `cpu`, 20 passes | clean: 38,400 sectors right on arrival and on read-back; 6.0 MB/s write, 13.5 MB/s read |
| R2 | `card-load`, 20 passes | clean: 38,400 sectors, with the card's DMA reading 1,982 x 16 KiB alongside; 5.5 / 9.1 MB/s |
| R3 | `out-dma+reset-each+card-load` | **the old fault, reproduced** in under 2.5 min: one 16 KiB DMA piece wrong (the PC's own data, 20 bytes early: 20 bytes lost at its start), 1 bad CBW, 6 DMA transfers stopped unfinished, 7 reconnects |
| R4 | `out-dma+card-load`, 5 min | 68 of 107 DMA pieces wrong (bytes inserted near the start: data late by 8-12 bytes), 52 bad CBWs, 61 reconnects |
| R5 | `out-dma`, 5 min | 52 of 89 wrong, 54 bad CBWs: the same **without** the card's DMA |
| R6, R8 | `uncached` | not run: the wrong bytes are the PC's own data, shifted, not stale memory, so the cache can't explain them |
| R7 | `out-dma+drain-first+card-load`, 5 min | still wrong. The first bad piece had no packet waiting (status 0x12) and began with zeros; the CPU pieces after it were wrong too (the stream out of step) |
| R9 | `out-dma+bytewise+card-load`, 4 min | 5 of 163 wrong, 14 bad CBWs; and 2.9 MB/s inside a transfer, far slower than the CPU |
| R9b | `out-dma+single32+card-load` | hung for the whole 25 min (as on 2026-12-16: it never completes); the player then left USB |
| R10 | `in-no-commit` | not run (the player had left USB) |

What it shows:

- The fault is the DMA reading EP2's FIFO port out of step with the
  packets. Bytes are read before a packet's data is there (zeros or junk
  inserted), or lost. The DMA then reaches its count early or late, the
  rest stays in the FIFO, and the next command arrives garbled (bad CBW)
  or the next transfer hangs. Every DMA mode tried does it. With stock's
  bursts, once out of step, nearly every other piece is wrong.
- It isn't the card's DMA (R5), packets waiting at the start (R7), or the
  PSRAM cache (the data is the PC's own, shifted).
- Inside a transfer, burst DMA moved about 22.5 MB/s, no better than the
  CPU (R1/R2's CPU figure was spoilt by the timer glitch, fixed since).
  Byte-wise DMA moved 2.9 MB/s.
- Verdict: **OUT DMA stays off.** What's left untried changes when
  packets may come in (no auto mode; the endpoint armed only once the DMA
  is set up). Nothing suggests that would beat the CPU.

### Part 2: k11 (2026-12-18, flashed 17:30)

k11 `9b086c0b...` (with the timer fix), flashed with `flashwatch.sh`
(203 of 207 sectors). The card wasn't touched: same module ID.

- A 256 MiB file written to the card in 1 MiB unbuffered writes, read
  back and compared, then deleted: **write 4.3 MB/s, read 9.4 MB/s, 0
  sectors wrong** (`usbramtest --file E:\ts17-speed-test.bin --mb 256`).
- USB transfer stats after it: not read. On 2026-12-19 the upstream
  hardware test (the u1 image; by `upstream-prs.md`, k10 goes back after
  it) replaced k11 before the screen was read, and the counters went with
  it. On 2026-12-21 the owner found no stats item: the player was no
  longer on k11. To do again: flash k11, then steps 3 and 4.
