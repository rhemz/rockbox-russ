# USB performance: where the time goes, and the plan

Written 2026-12-21, on k11 (the owner's build). Everything here was
measured on the owner's TS17 with its 32 GB SDHC card (FAT32, 64 KiB
clusters) and a Windows 10 PC, unless it says otherwise. Raw outputs:
[results/usb-ramtest-2026-12-18/](results/usb-ramtest-2026-12-18/); the
runs themselves: [test-plan-k11.md](test-plan-k11.md).

## Where it stands

| | k11 now | k8 (the k-port) | What each side manages alone |
|---|---|---|---|
| Writes to the player | **4.3 MB/s** | 5.4 MiB/s (5.7 MB/s) | the card, by DMA with k8's driver: 11.8 MB/s. USB into the RAM disk: 6.0 MB/s, but with small, random commands (see "Measurements") |
| Reads from the player | **9.4 MB/s** | 10.7 MiB/s (11.2 MB/s) | the card: 14.3 MB/s. USB from the RAM disk: 13.5 MB/s |

Writes are the slow direction and the subject of most of this document.
In short:

- The card write is the long step: 2.37 ms per 16 KiB piece. USB takes
  1.38 ms to receive a piece, and the code is built so that for most
  pieces that happens while the card writes the piece before (Phase 0's
  trace is to confirm it does).
- About 1.07 ms per piece (28 % of the time) goes on neither the card nor
  USB data. The k11 counters can't say where. Finding it is the first
  step.
- Upstream's card driver, used since k9, writes a piece in 2.37 ms; k8's
  own driver did it in about 1.39 ms. That difference is about what
  writes lost between k8 and now.
- USB OUT DMA wouldn't help. It is broken on this controller anyway (the
  RAM test, 2026-12-18), and it could only shorten the USB receive, which
  is already hidden behind the card. It stays off.
- With both fixed (card at k8's speed, the lost millisecond gone), the
  model below gives about 8.8 MB/s. Realistically: 6-9 MB/s.

## How a write travels today

The file test writes in 1 MiB requests, and Windows' mass storage driver
splits them into **64 KiB SCSI WRITE(10) commands**. (Seen in the counters:
3 of every 4 pieces found packets already waiting, which is what the
2nd-4th pieces of a 64 KiB command do.) One command, step by step:

1. **The command (CBW, 31 bytes)** comes on EP2 OUT. The interrupt
   (`usb_drv_int()` → `ep_out_irq()` → `out_drain()` in
   `firmware/target/arm/lark/usb-drv-lark-dma.c`) copies it with the CPU
   and calls `complete()`, which calls `usb_core_transfer_complete()`.
   That posts an event to the USB thread's queue (`firmware/usb.c`,
   `usb_signal_transfer_completion()`). The USB thread
   (`PRIORITY_SYSTEM`; the CPU is boosted to 128 MHz while mass storage
   runs, `needs_cpu_boost`) runs `usb_storage_transfer_complete()` →
   `handle_scsi()` → WRITE(10) → `receive_block_data(buffer 0, 16 KiB)`.
2. **Receiving a piece.** `usb_drv_recv_nonblocking()` → `start()` arms
   the transfer. Packets already in the FIFO are taken at once
   (`out_drain()`); the rest come by interrupt, each 512-byte packet read
   by the CPU from the FIFO port (`fifo_read()`, 32-bit reads) inside the
   interrupt handler. EP2's FIFO has 2 packet buffers in auto mode (FIFO
   0x800-0xbff); reading a packet's last byte re-arms its buffer.
3. **Piece done.** After 16 KiB, `complete()` posts the completion. The
   USB thread (`firmware/usbstack/usb_storage.c`, state
   `RECEIVING_BLOCKS`) first arms the next 16 KiB into the other buffer,
   then calls `storage_write_sectors()` for the piece it has. In
   `firmware/target/arm/lark/sd-lark.c` (upstream's driver),
   `transfer()` does: CMD25 for 32 blocks with the data by DMA (channel 4,
   single 32-bit words), waiting in a loop that calls `yield()`; CMD12
   (R1b: spins on DAT0 until the card's busy ends); then CMD13 until the
   card is ready again (`wait_card_ready()`, also with `yield()`).
4. **Meanwhile** the interrupt fills the other buffer. When the card write
   returns, the USB thread takes the next completion, and so on.
5. **The status (CSW, 13 bytes).** After the last piece's card write,
   `send_csw()` sends it on EP1 IN (by the CPU: it is short) and arms EP2
   OUT for the next command at once. Windows sends the next command when
   it has the status.

Buffers: `USB_WRITE_BUFFER_SIZE` and `USB_READ_BUFFER_SIZE` are 16 KiB
each, two of each (`firmware/export/config/ts17.h`), so the card works on
one piece while USB moves the next. A 64 KiB command is 4 pieces.

Reads mirror this: the card reads piece N+1 while EP1 IN sends piece N by
DMA (channel 5).

## Measurements

### The k11 counters (2026-12-21)

The "USB transfer stats" screen (System > Debug (Keep Out!), last item;
`firmware/target/arm/lark/xferstats-lark.c`). Taken after a checked
256 MiB file test (`usbramtest --file E:\ts17-speed-test.bin --mb 256`),
counters cleared first. The card received 512 MiB: the tool sets the
file's length first, and Windows writes that as zeros before the timed
writes. Both halves are large sequential writes.

| Counter | Value | What it measures |
|---|---|---|
| USB OUT data | 32,979 transfers, 524,379 KiB | EP2 receives of 1 KiB and more (the 16 KiB pieces) |
| inside a transfer | 11.7 MB/s; avg 1,376 us, max 1,536 us | from arming a receive to its last packet |
| gap | avg 2,410 us (32,793 gaps) | from one receive's end to the next one's arming |
| waiting | 24,600 (74.6 %) | receives that found packets already in the FIFO |
| by DMA, failed, DMA stopped | 0, 0, 0 | |
| Card writes | 32,838 calls, 1,048,803 blocks, 6.8 MB/s | `transfer()` calls for writes, whole call |
| per call | avg 2,370 us, max 30,407 us | the max is the card pausing to manage its flash |
| data alone | 8.7 MB/s (1.88 ms per 16 KiB) | CMD25 and its DMA |
| stop | avg 504 us | CMD12 including its busy (the card programming the last blocks) |
| busy | not sent; about 0 | CMD13 until ready: 2,370 - 1,883 - 504 leaves nothing |

Card reads: the screen has them (lines 13-14); not yet read out.

### Other figures

- **The card alone, k8's driver** (`rea\rockbox-ts17`
  `rockbox/firmware/target/arm/lark/ts17/sd-ts17.c`, measured
  2026-12-16): 14.3 MB/s reads, 11.8 MB/s writes by DMA (by the CPU 12.6
  and 9.8). The card's busy after 16 KiB writes was negligible (0.06 s in
  93 MiB).
- **USB alone, the RAM test image** (2026-12-18, R1): 6.0 MB/s writes and
  13.5 MB/s reads, clean. The tool writes `DATA.BIN` in random chunks of
  1-256 sectors, one Windows call each, so these include many small
  commands and Windows' per-call cost; they are not a ceiling for 64 KiB
  commands. Inside a transfer the CPU moved roughly 30 MB/s (0.45 ms
  per transfer of ~13 KiB, about 0.55 ms per 16 KiB; that run still had
  the timer glitch fixed since).
- **R2** (the same with the card's DMA reading alongside): 5.5 / 9.1 MB/s.
- **k9/k10**: 3.3-3.5 MB/s writes, the owner's observation while
  copying files (not the checked file test, so not directly comparable).

## The time budget

A model per 64 KiB command (4 pieces):

- R: receiving a piece (1.376 ms, measured);
- W: the card writing a piece (2.370 ms, measured);
- H: each piece's handover: from the moment the USB thread could act on
  a finished piece to the next card write starting;
- Y: each command's turnaround: last card write done → CSW → Windows →
  next CBW → first piece armed.

The thread arms the next piece before writing the current one, so a
piece's receive overlaps the card write before it, except the first
piece of each command:

    T = R + W + 3·max(W, R) + 4H + Y

With W > R that is R + 4W + 4H + Y. Measured: T = 4 × (1.376 + 2.410) =
15.14 ms per command, so **4H + Y = 4.29 ms**: either about 1.07 ms per
piece, or about 4.3 ms per command, or a mix. Neither looks reasonable:
a handover is a queue event and a thread switch (microseconds), and a
CSW/CBW exchange should fit in a few 125 us microframes. So there is a
delay we don't know about. Where the 125 s went:

| Part | Time | Share |
|---|---|---|
| the card writing | 78 s | 62 % |
| the first piece of each command, nothing else running | 11 s | 9 % |
| 4H + Y, unexplained | 35 s | 28 % |

A second reading fits the counters as well: if the next piece received
nothing while the card wrote (receive and card taking turns), each piece
would cost R + W + 0.04 ms = 3.79 ms, which is exactly the measurement,
and Y would be a plausible 0.16 ms per command. But the code arms the
next piece before the card write, and the receive time (1.38 ms from
arming) shows the data does flow then: if it waited for the card, that
time would be 3.7 ms. Phase 0's trace settles which is true.

### Estimates

From the model (MB/s = 65.5 / T in ms). The 0.5 ms for what's left of
4H + Y is a guess.

| Change | W | R | 4H+Y | T | MB/s |
|---|---|---|---|---|---|
| today | 2.37 | 1.38 | 4.29 | 15.1 | 4.3 |
| card as fast as k8's driver | 1.39 | 1.38 | 4.29 | 11.2 | 5.8 |
| the lost time down to 0.5 ms per command | 2.37 | 1.38 | 0.5 | 11.4 | 5.8 |
| the card's busy after CMD12 hidden | 1.87 | 1.38 | 4.29 | 13.1 | 5.0 |
| card at k8's speed and the lost time gone | 1.39 | 1.38 | 0.5 | 7.4 | 8.8 |
| that, and USB receiving at the RAM test's speed | 1.39 | 0.55 | 0.5 | 6.6 | 9.9 |

The last row is the only one where the USB receive matters, and the only
place OUT DMA (or a faster CPU copy) could help.

## USB OUT DMA: closed for now

- The 2026-12-18 RAM test (test-plan-k11.md, part 1) reproduced the old
  fault with card writes dropped: the DMA reads EP2's FIFO port out of
  step with the packets, inserting zeros or losing bytes. The next
  command then arrives garbled (bad CBW) or the next transfer hangs. It
  happens in every mode tried: stock's burst (CTL 0x84), byte-wise
  (0x220084, 5 of 163 pieces wrong and only 2.9 MB/s), single 32-bit
  (0x20084, never completes), with the waiting packets taken by the CPU
  first, and with the card idle. It isn't the PSRAM cache (the wrong bytes
  are the PC's own, shifted) or the card's DMA.
- Burst DMA moved about 22.5 MB/s inside a transfer, slower than the CPU
  (~30 MB/s without the card).
- Untried: auto mode off, the endpoint armed only once the DMA is set up.
- Revisit only if USB receive becomes the limit (the last estimate row),
  and only in the RAM test image first (the owner's rule: never on a real
  card without reproducing the fault and clearing a fix in a RAM test).

## The plan

Each phase is one numbered build with a test plan and recorded results
(CLAUDE.md). Phases 1, 3 and 4 change the card write path: see "Safety"
before any of them.

### Phase 0: find the lost time (no behaviour change)

1. **An event trace.** A ring of, say, 512 entries (event, µs timestamp
   from `lark_xstats_usec()`, one argument) recorded in the driver and
   usb_storage:
   - EP2 receive armed / finished (driver, `out_started()` and
     `out_finished()`);
   - completion seen by the USB thread (`usb_storage_transfer_complete()`
     entry, with state and direction);
   - card write start / end (`sd-lark.c transfer()`);
   - CSW queued (`send_csw()`), CSW IN finished (driver `complete()` on
     EP1), CBW finished (driver), CBW handled (`handle_scsi()`).

   Shown on the debug screen and written to `/.rockbox/usbtrace.txt` on a
   debug menu action after unplugging. The timeline of one 64 KiB command
   answers the question directly: is the gap before the CBW (Windows),
   after it (the device), or between pieces? usb_storage.c is shared
   code: keep the hooks behind `#ifdef TS17_LARK` (as the RAM test's
   hooks are).
2. **More counters** on the stats screen: commands and sectors per command
   (confirms 64 KiB), and averages for each interval of the trace above.
3. **Fix the file test:** `usbramtest --file` should not call
   `SetLength`, so Windows doesn't write the file twice (half the time and
   card wear). Keep the read-back compare.
4. **Also ask for** all 14 lines of the stats screen, including busy and
   card reads.

Done when the 4.29 ms per command is split into named parts to within
0.1 ms.

Possibly useful on the PC side, without installing anything: Windows'
built-in USB event tracing (ETW providers for the USB stack, started with
`logman` or `netsh trace`, admin needed) timestamps each transfer as the
PC sees it. Unverified here; try only if the device-side trace leaves the
answer on the PC's side.

### Phase 1: the card driver's waits and clock

k8's driver wrote 16 KiB in about 1.39 ms; upstream's takes 2.37. The
same commands (CMD25, CMD12 with busy, CMD13 until ready) and both DMA
single 32-bit words. The differences:

| | k8 (`sd-ts17.c`) | now (`sd-lark.c`) |
|---|---|---|
| waiting for the data | spins on the DMA channel's done bit | loops until both the controller's start bit and the DMA's GO bit clear, calling `yield()` each time |
| waiting for ready (CMD13) | spins | `yield()` between tries |
| card clock | 32 MHz from the crystal, SD_CTL timing 8 | 38.4 MHz from the PLL, delay code 8 |

Experiments, one change at a time, each measured with the stats screen
(data alone, stop, busy) and the checked file test:

1. Spin instead of `yield()` in `dma_blocks()` and `wait_card_ready()`.
   Spinning holds every other thread off for up to ~2 ms per piece; fine
   in USB mode, but playback and recording read and write the card too.
   So: spin only while USB mass storage is active, or spin for up to
   ~200 µs and then yield.
2. End the data wait on the DMA channel's done bit, as k8 did, if the
   controller's start bit clears later. Keep checking the card's CRC
   status (`rsp_kind[kind].fail`) afterwards.
3. 32 MHz against 38.4 MHz. 38.4 MHz's bus could carry 19 MB/s, yet data
   alone is 8.7 MB/s, so the clock is probably not the limit. Check.

Expected: W from 2.37 ms to 1.4-1.9 ms; writes 5-6 MB/s alone, more with
Phase 2. Reads may gain too (the same waits).

### Phase 2: remove the lost time (depends on Phase 0)

What to do depends on where the trace puts it. Candidates:

- **The device's handover** (a finished piece waiting for the USB
  thread): look for what runs between `storage_write_sectors()`
  returning and the next one starting. Candidates: other threads getting
  the CPU through the card driver's `yield()`s, the queue, and
  `usb_core`'s own handling. If it's thread switching, Phase 1's spinning
  may already fix it.
- **The device's turnaround** (CSW to the next command's first piece):
  the CSW on EP1 IN by the CPU, the CBW on EP2 OUT, and the thread's two
  wake-ups (CSW finished, CBW in). Check the EP1 IN path doesn't wait
  for something (`in_manual()` after IN DMA), and that the CBW's arming
  happens while the CSW is still queued (it does: `send_csw()` arms it).
- **Windows' turnaround** (CSW to the next CBW): not ours to change. The
  commands' size is Windows' choice (64 KiB here); larger commands would
  spread the turnaround and the unoverlapped first piece over more data.
  Whether a device can ask for more (the Block Limits VPD page, 0xB0,
  "maximum transfer length") or a Windows setting raises it is unknown.
  Check before relying on it.

### Phase 3: hide the card's busy after CMD12

Today every 16 KiB piece ends with CMD12, whose R1b busy lasts about
0.5 ms while the card programs the last blocks. Nothing overlaps it. If
`sd-lark.c` returned once CMD12 has its response, without waiting for
DAT0, and waited for ready before its *next* command instead, the busy
would overlap the handover and the next piece's receive.

The catch: the last piece of a command would then be acknowledged (CSW
"good") before the card finished programming it. To keep today's
guarantee, wait for ready before the CSW: a call from usb_storage
(behind `TS17_LARK`) or a storage flush before `send_csw()`. Also wait
before any read, before USB disconnect, and before shutdown.

Expected: up to 0.5 ms per piece if the handover is at least that long;
otherwise less.

### Phase 4: fewer stop commands

A 64 KiB command is written as four CMD25 + CMD12 pairs, each with its
busy. Ways to have fewer:

- **One CMD25 for a whole command**, leaving the card in its receive
  state between pieces and sending CMD12 only after the last. The SD
  protocol allows a pause between blocks of a multi-block write.
  Unknown: whether this controller can continue one data command across
  separate DMA starts (SD_BLK_NUM is set per command). Try in the spare
  sectors first (see "Safety").
- **ACMD23 (SET_WR_BLK_ERASE_COUNT)** before CMD25 with the block count:
  standard SD, lets the card pre-erase; speeds multi-block writes on some
  cards. Cheap to try.
- **Larger pieces** (32 or 64 KiB buffers). Fewer stops, but with 64 KiB
  commands the unoverlapped first piece grows. The model says this helps
  only if most of the lost time is per piece (H), not per command (Y):
  decide after Phase 0.

### Phase 5: the USB receive (only once the card is faster than it)

Today R is hidden. It matters once W gets near or below 1.38 ms.

- Why R is 1.38 ms with the card writing and ~0.55 ms without: memory bus
  contention with the card's DMA, interrupt latency, or Windows' pacing
  once the device has refused packets (a full FIFO makes a high-speed
  host poll with PING). The trace (Phase 0) can tell the CPU's copy time
  from waiting for packets.
- More OUT packet buffers: the endpoint control's bits 1:0 give 1-4
  buffers; 4 × 512 bytes fit EP2's FIFO from 0x800 to 0xfff (0xc00-0xfff
  is unused today: normal builds offer only EP1 IN and EP2 OUT). Lets the host send further
  ahead across handovers. Unverified on the hardware: RAM test first.
- A faster copy: unrolled `ldm`/`stm`-style word copies from the FIFO port
  in `fifo_read()`.
- OUT DMA, only through the RAM test (see above).

### Phase 6 (the owner's call): write caching

Acknowledge a command before its last piece is on the card (SCSI write
cache enabled; flush on SYNCHRONIZE CACHE, eject and unplug). This
overlaps the first piece of the next command with the card and removes
most of Y from the card's path. It is what most USB sticks do. Risk: a
cable pulled without Eject loses the last piece, and a failed card write
is reported late or not at all. Only if the owner wants it after
Phases 0-4.

### Reads (separate, later)

9.4 MB/s against 14.3 MB/s for the card alone. The same analysis applies
(card reads lines on the screen, the trace with IN events). Phase 1's
spinning may help reads too.

## Safety

- **The card holds the owner's music.** Before any build that changes the
  card write path: a backup of the card, or a spare card. A spare card
  first for Phase 4's experiments.
- **Spare sectors.** The card's partition starts at LBA 64; LBA 8-31 and
  48-55 held zeros when checked (rea\rockbox-ts17 `docs/hardware.md`,
  2026-12-15). k-port tests wrote LBA 16-23 there and put zeros back.
  Re-check those sectors before using them, and only with the owner's go.
- **Every card-path build** passes, in order: the checked file test (every
  sector read back and compared), then the owner's multi-GB copy test,
  before it is anyone's daily build.
- **USB-side changes** (Phases 0, 5) go through the RAM test image first:
  it serves a RAM disk and drops card writes, so the card can't be hurt
  (build: `TS17_USB_RAMTEST`, see test-plan-k11.md part 1).
- **USB OUT DMA** stays off on a real card unless its fault is reproduced
  and a fix cleared in the RAM test (CLAUDE.md).
- A pull request on this fork stays a draft until the harness runs and
  the owner's multi-GB test pass.

## Tools

- **The stats screen**: System > Debug (Keep Out!) > USB transfer stats,
  the last item. play/pause clears, previous leaves. The counters last
  until the player turns off. `xferstats-lark.c`.
- **`tools/ts17/usbramtest.cs`** (build with csc, as `lark.cs`):
  - `usbramtest --file E:\ts17-speed-test.bin --mb 256`: any drive; writes
    a file in 1 MiB unbuffered writes, reads it back, compares, deletes
    it.
  - `usbramtest [E:] --mode M --passes N`: the RAM test image's checked
    passes; modes: `cpu`, `card-load`, `out-dma`, `uncached`,
    `drain-first`, `bytewise`, `single32`, `reset-each`, `in-uncached`,
    `in-no-commit`, combined with `+`.
- **The RAM test image**: configure as for a normal build, then add
  `-DTS17_USB_RAMTEST` to `EXTRA_DEFINES`. Its module ID differs, so it plays
  no music; it never writes the card, so flash it, and go back to the
  normal build, with `flashwatch.sh` alone.
- **Flashing**: `tools/ts17/flashwatch.sh` (image only) and `flashsync.sh`
  (image and the card's `.rockbox`), from the main checkout's
  `tools/ts17` where `lark.exe` is built.

## Open questions

1. Where do 4.29 ms per 64 KiB command go? (Phase 0)
2. Why does upstream's driver take 2.37 ms per piece where k8's took
   1.39? Waiting style, the clock, or something else? (Phase 1)
3. Can the controller continue one CMD25 across DMA starts? (Phase 4)
4. Why does USB receive take 2-3 times as long with the card writing?
   (Phase 5)
5. Does anything let Windows send more than 64 KiB per command? (Phase 2)
6. Why does OUT DMA read the FIFO out of step? (Only if it's ever needed.)

## Files

- `firmware/target/arm/lark/usb-drv-lark-dma.c`: the USB driver (normal
  builds).
- `firmware/usbstack/usb_storage.c`: mass storage (shared code).
- `firmware/target/arm/lark/sd-lark.c`: the card driver (upstream's).
- `firmware/target/arm/lark/xferstats-lark.c`, `xferstats-lark.h`: the
  counters and the stats screen's lines; `apps/debug_menu.c`: the screen.
- `firmware/target/arm/lark/usb-ramtest-lark.c`: the RAM test image's disk
  and checks.
- `firmware/export/config/ts17.h`: buffer sizes, the RAM test's settings.
- rea\rockbox-ts17: `docs/hardware.md` ("USB", the SD controller),
  `docs/port-log.md` (the k-port's USB and card history),
  `rockbox/firmware/target/arm/lark/ts17/sd-ts17.c` (k8's card driver).
