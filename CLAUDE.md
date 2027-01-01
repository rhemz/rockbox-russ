# CLAUDE.md: the owner's Rockbox fork (rockbox-russ)

This is the owner's fork of jaydens-tasty-slop/rockbox (remote `upstream`;
`origin` is github.com/rhemz/rockbox-russ). It is "Rockbox the way the
owner likes it", for the TS17 for now: upstream's TS17 port plus the
features and preferences from the owner's own independent port (k1-k8),
merged on 2026-12-18. Read `docs/ts17/integration.md` (what came from
where), `docs/ts17/test-plan-k15.md` (current build, k15),
`docs/ts17/test-plan-k13.md` (kids mode, k13 and k14) and
`docs/ts17/upstream-suggestions.md`. Upstream's `AGENTS.md` describes its
own process; see "Upstream" below for how it applies here.

Related, outside this repo: `C:\Users\russ\Documents\Projects\rea\` (the
workspace: `tools/` toolchains, `build/` build folders, the old port) and
the private backup repo `rea\rockbox-ts17` (the independent port at k8:
`docs/hardware.md` facts, `docs/port-log.md` history, `docs/modes.md`).

## Owner's standing rules

- **Never co-sign commits**: no `Co-Authored-By` or "generated with" lines,
  ever (also in `~/.claude/CLAUDE.md`).
- **This repo**: full permission to commit, branch, push and open pull
  requests on `origin` (granted 2026-12-18). **Everything goes through a
  pull request on this fork; never commit or push straight to `master`
  unless the owner says so for that change** (owner, 2026-12-18). Pull
  requests to upstream only with the owner's explicit go; none to
  official Rockbox.
- **Plan first** for anything risky; ask before any flash write outside the
  dev loop.
- **Flash safety**: never write NOR below 0x14000. The image goes at NOR
  0x15000+ (XIP 0x10001000) through the dev loop (approved). State it first
  before writes outside fw0_sys (0x14000-0x1bafff), any change to the
  rescue stub at 0x14000 (pinned, sha256 aa13ea64...44f0f), or restoring
  stock. `lark` enforces the range and the stub.
- Tests that need key presses boot only on the owner's "go".
- USB OUT DMA stays off; never on a real card without reproducing its fault
  in a RAM test first.
- Portable tools only, no system installs (toolchains in `rea\tools`).
- Never commit stock dumps, decompiled stock code or card images.
- Say "on/off" for the power key and "Back" for the bottom ring key (never
  "Down").
- Doom: the owner doesn't care; it stays out of TS17 builds.
- Deliver work as one numbered test build (kN) with a test plan of exact
  menu paths, checked in the code first; record the results.
- **With every change** (owner, 2026-12-18):
  1. Update `README.md`: the current build, the feature status table, and
     the differences from upstream (behaviour and defaults, configuration,
     performance, drivers and shared code).
  2. Update the modes and keys flow diagram (mermaid, in `README.md`)
     when starting, stopping, USB, charging, recovery, screen or key
     behaviour changed.
  3. Most of this fork's work is not for upstream (owner, 2026-12-19):
     the owner's features and preferences stay here. After working
     through an issue with the owner, consider one question: is it a
     **genuine hardware finding on a player upstream supports**? For
     example, a pin, register, timing or driver bug on the TS17, the kind
     upstream takes (its players and their bugs; generic Rockbox changes
     are out of its scope). If so:
     - say so in the summary, as a possible upstream item;
     - add it to `docs/ts17/upstream-suggestions.md` as a candidate.

     The owner decides whether it goes. If not, don't list it and don't
     suggest it. Nothing is sent upstream without the owner's go.
  4. Kids mode (owner, 2026-12-24): run the `kids-mode-check` skill
     (`.claude/skills/kids-mode-check`; its script is `bash
     tools/ts17/kids/check.sh`, in MSYS2 bash so its logic test has a
     compiler) on the change, and after every upstream
     merge. A locked kid's player allows only what
     `docs/ts17/kids-mode.md` lists. A new feature stays out of kids
     mode until the owner says a kid may have it: ask, don't decide. Say
     the result in the summary and the pull request. When kids mode
     itself changes, update `docs/ts17/kids-mode-guide.md` (the tour with
     pictures, linked from `README.md`) along with the reference, and
     redraw its screens (`node tools/ts17/kids/screens.js`).
- Each pull request on this fork (rhemz/rockbox-russ) carries its
  summary and test notes, plus a line naming it an upstream candidate
  when it is one. Work goes on a branch, never on `master` (see "This
  repo" above).
- **CI only with `run-ci`.** GitHub Actions minutes are limited: the
  workflows build only a pull request that has the `run-ci` label (or a
  manual run), never a push. Whenever you open a pull request on this
  fork, ask the owner whether to add `run-ci`; the default is no. Add it
  only on a yes (`gh pr edit <n> --add-label run-ci`; adding it starts the
  build). Don't start manual runs unasked (owner, 2026-12-18).

## Owner's preferences in this build

Own keymap (`apps/keymaps/keymap-ts17.c`: ring as the YP3's five keys,
Vol keys = volume, on/off tapped = Now Playing from lists / screen off on
Now Playing / back elsewhere, on/off on a dark screen only lights it, hold
previous = main menu, hold next = quickscreen, keyboard Vol+ = cursor
back); on a dark screen with a track loaded, previous/play/next control
playback anywhere but Now Playing; voice menus off; no backdrop (black);
first keypress in the dark only lights the screen unless music plays;
-40 dB first-start volume; keyclick 95/110/140 %, none on Now Playing or
the radio; headphone unplug pauses; USB-screen holds (on/off 3 s =
download mode, play/pause 3 s = charge only); Windows' Eject leaves the
USB screen; no welcome screen, ever; an unset clock starts 2027-01-01;
language US English; no upstream themes; voice files in Kokoro's
af_nicole (US English) and bf_isabella (English), FM frequencies spoken as
the bare number (2026-12-18).

## Build (Windows, MSYS2 bash: `rea\tools\msys64\usr\bin\bash.exe -l`)

```sh
source /c/Users/russ/Documents/Projects/rea/tools/rbenv.sh   # Arm GNU 15.2 on PATH
B=/c/Users/russ/Documents/Projects/rea/build/russ-ts17         # build folder, outside the repo
mkdir -p $B && cd $B
/c/Users/russ/Documents/Projects/rockbox-russ/tools/configure --no-ccache \
    --compiler-prefix=arm-none-eabi- --target=ts17 --ram=4 --rbdir=/.rockbox --type=N </dev/null
sed -i 's/^export EXTRA_DEFINES=.*/export EXTRA_DEFINES=-DTS17_RECOVERY_WATCHDOG/' Makefile  # as the release
make $PWD/lang_enum.h; make -k -j8       # core, codecs, plugins (some C++ games fail with GCC 15)
```

After a change to `firmware/export/config/ts17.h` or `tengsen.h`: `make
$PWD/firmware/common/config.o`, `make -B $PWD/apps/features
$PWD/apps/genlang-features`, `make -B $PWD/module_build_id.lds`, then the
build. If `module_build_id.lds` changed, every codec and plugin must be
rebuilt and the card migrated.

Then (MSYS2 bash, from the repo):
- voice files: `BUILD=$B VOICETOOLS=/c/Users/russ/Documents/Projects/rea/build/voicetools
  bash tools/ts17/voice/make-voice.sh english-us` (and `english`); rebuild
  them whenever `apps/lang/english.lang` or the features change. They are
  spoken by Kokoro (neural, local; `tools/ts17/voice/get-kokoro.sh` once
  fetches it into `rea\tools`), each language in the owner's chosen voice
  (make-voice.sh's defaults); about 5 min per language.
  From a worktree under `.claude/worktrees`, add
  `TOOLS=/c/Users/russ/Documents/Projects/rea/tools`: the voice scripts
  look for `../rea/tools` beside the repo, which a worktree is not.
- card tar: `bash tools/ts17/fulltar.sh $B` (`make fulltar` stops at the
  C++ games GCC 15 can't build).
- card folder: `bash tools/ts17/stagecard.sh $B <new folder>`.
- image: `bash tools/ts17/mkimage.sh $B` gives `$B/rockbox-nor-15000.bin`.

## Flash (Git Bash, from `tools/ts17`, lark.exe built there)

Ask the owner to enter download mode (on/off held 3 s on the USB screen),
then run in the background:
- same module ID as the card: `bash flashsync.sh IMAGE CARDDIR`
- new module ID: `bash flashmigrate.sh IMAGE CARDDIR` (keeps the old
  `.rockbox` as `.rockbox-before-<date>`, carries config, resume, playlist)

The card (owner, 2027-01-01): the 32 GB FAT32 one labelled **JACK**, in use
since 2026-12-25 (labelled TS17 then). Windows doesn't always give it the
same drive letter, and the scripts default to `E:`: find it by its label,
check it is the player's (`.rockbox` on it) and pass the letter, as in
`CARD=/g bash cardmigrate.sh CARDDIR`.

Record sectors written, the image's sha256 and the card counts in
`docs/ts17/`.

## Caveats

- The ELF starts with the stub's sector at 0x10000000; never flash it:
  `mkimage.sh` checks it equals the pinned stub and drops it.
- A kid's player (kids mode on, `docs/ts17/kids-mode.md`) is charge-only
  on USB while locked: for the card step of a flash, or to load music, the
  owner opens a parent session first (Vol+ and play/pause held 2 s, then
  the PIN) and replugs. Its settings are `kids_config.cfg`, not
  `config.cfg`.
- Release builds (`TS17_RECOVERY_WATCHDOG`, not dev) are failsafe: a crash
  or hang powers off; download mode only when asked.
- Normal builds use `usb-drv-lark-dma.c`; dev builds (`TS17_DEV`) use
  upstream's `usb-drv-lark.c` (more endpoints for the serial console).
- Module build ID = hash of the preprocessed `plugin.h`; anything it sees
  (config, settings struct, lang enum) changes it.
- Voice files must match the build's string set exactly; the player loads
  `<language>.voice` for the language in use, with no fallback.
- `tools/genlang` keys its English id cache on the features (fixed here);
  `lark` and the scripts live in `tools/ts17/` (`.sh` kept LF).
- **LF only** (owner, 2027-01-01): no CRLF in this repo's working tree,
  on Windows too. `.gitattributes` says `eol=lf`; each clone also needs
  `git config core.autocrlf false` and `git config core.eol lf` (set in
  the owner's clone, shared by its worktrees; Git for Windows' system
  default is `autocrlf=true`). Write every file with LF. A checkout from
  before the change still has CRLF files: `git rm -rq --cached . && git
  reset -q --hard` on a clean tree rewrites them.
- Upstream's CI uses GCC 10.3; we build with GCC 15.2: some C++ plugins
  (14 Arduboy games on k15) fail here and are simply absent.
- An incremental build can differ from a fresh one in link order only;
  compare builds with `arm-none-eabi-nm -n -S`.

## Upstream

- Sync: `git fetch upstream && git merge upstream/master`; resolve, build,
  rebuild voice files if strings changed, migrate the card if the module ID
  changed. Then the kids mode check ("With every change", 4): a merge can
  drop a hook or add a key, menu or screen.
- Keep shared-code changes behind TS17/feature defines where practical, no
  stock firmware addresses in code or comments, focused commits prefixed
  with the area (upstream's conventions), so merges stay easy.
- Upstream's clean room: a session that has read stock firmware may not
  write code for upstream. Sessions here have; contributions go as bug
  reports, facts for its fact gate, or code from a fresh session that never
  saw stock firmware (docs/ts17/upstream-suggestions.md).
- Sending a PR upstream (only with the owner's go): follow
  `docs/ts17/upstream-prs.md`. That covers the implementer brief, a branch
  from `upstream/master` in its own worktree, and the draft until a
  hardware test. The owner writes every PR description and issue there:
  hand them a plain facts list, never prose, and post only their own
  text. jaydens-tasty-slop/rockbox#40 and #45 (2026-12-19) are the models.
