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
| RAM test | `russ-ts17-ramtest\rockbox-ts17-russ-k11-ramtest.bin` | `e17b34c1...c8f18e` |
| k11 | `russ-ts17-k11\rockbox-ts17-russ-k11.bin` | `3eb68bf5...db0d589a` |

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
   stats**. Take a photo of the screen, or scroll with next and read out
   the lines. (play/pause clears the counters; previous leaves.)
   - [ ] "USB OUT data" shows transfers and a rate; "Card writes" shows
         calls, rate, and the stop and busy averages.

What the lines mean: "USB OUT data" is the USB side of each 16 KiB
piece, from the start of its receive to its end. "Card writes" is the
card side; "data alone" is the transfer without the stop command and the
card's busy time after it. If the card side is the slow one, the fix is
in the card write path and no DMA is needed. If the USB side is, OUT DMA
(once the RAM test clears it) is the fix.

## Results

(to be filled in)
