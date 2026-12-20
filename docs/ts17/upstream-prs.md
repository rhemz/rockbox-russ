# Sending a change upstream (jaydens-tasty-slop/rockbox)

This is how this fork turns an item from `upstream-suggestions.md` into a
pull request upstream. Only with the owner's go for each PR. Most of the
fork's work never comes here: only a genuine hardware finding on a player
upstream supports is a candidate (`upstream-suggestions.md`, top).

## What upstream takes, and who writes what (2026-12-18)

Upstream changed its rules on 2026-12-18 (`docs/CONTRIBUTING`, `AGENTS.md`):
- **Scope:** new players, bugs on those players, and features meant for
  those players. Generic Rockbox core changes belong at rockbox.org, and
  this fork doesn't send PRs there (the owner's rule). So only
  player-specific changes go upstream.
- **People write the words:**
  - The owner writes every PR description, issue and comment, in their own
    words, after digesting the change.
  - Claude never writes or edits PR descriptions, comments or issues there,
    and refuses to open a PR without the owner's own text.
  - Claude may write the code and commits (through a clean-room
    implementer, below), and hands the owner a plain list of facts (what
    changed, why, how it was tested) to write from.
- **No unattended PRs:** every PR has the owner's explicit intent behind
  it.

History:
- jaydens-tasty-slop/rockbox#35, the low-memory database, was closed. The
  maintainer doesn't want `TAGCACHE_LOWMEM` on the 4 MiB TS17, and upstream
  Rockbox is reworking that logic. He also asked for descriptions written
  by people.
- jaydens-tasty-slop/rockbox#36, the FM scan backlight, was closed as
  generic core.
- jaydens-tasty-slop/rockbox#37, #38 and #39 (generic core) were closed by
  the owner.
- jaydens-tasty-slop/rockbox#40 (headphone detect) and #45 (quiet DAC
  power-up), both TS17 hardware findings, went ready for review on
  2026-12-19 with the owner's own descriptions, after the owner's
  hardware test. They are the models for later PRs.

## Rules that come from upstream's AGENTS.md

- **Clean room.** A session that has read stock firmware or its
  disassembly must never write or edit upstream code. This fork's working
  sessions have read it. So the code, the commits and the push are done
  by a **fresh implementer session** (a subagent or a new session) whose
  brief holds only Rockbox facts:
  - the bug, as seen in Rockbox's code and on the player;
  - which files and defines are involved.

  It hands back a plain list of facts for the owner's description, not
  prose.

  The brief tells it what it must not open: `rea\` (dumps, Ghidra, the old
  port) except the toolchain, and this fork's `docs/ts17/` and
  `tools/ts17/`. It also must not open this fork's working tree, branches
  or commits; the fork's own versions of fixes were written by sessions
  that read stock firmware. Hardware facts that came from stock firmware
  never go straight into an implementer's brief. Either they go upstream
  as an issue for its analyst and fact gate, or, when the owner chooses,
  through our own fact gate (below).
- **The brief is checked against the code.** The implementer verifies
  each fact in upstream's code first, and stops and reports if one
  doesn't hold, rather than forcing a change. Before briefing, look for an
  existing upstream fix or workaround (`git log upstream/master -S...`).
- **Conventions:**
  - Area-prefixed plain subjects (`ts17: ...`).
  - Commit bodies say what changed and why.
  - Upstream Rockbox style.
  - Shared code behind a target or feature define, so other targets
    build byte-identical.
  - No stock addresses or "as stock does".
  - No personal data, `@` mentions or `#N` references.
  - No co-author or AI attribution lines (the owner's rule).
- **Testing:** say what was tested, on hardware or in the simulator.
  Open the PR as a **draft** until the change has run on the owner's
  player, then mark it ready. A host tool fully tested on the PC (genlang,
  for example) has no player test to wait for; the owner may mark it
  ready at once.

## Facts from the stock firmware (our fact gate)

Upstream's AGENTS.md has three roles, each a separate session: analyst,
fact gate and implementer. When the owner chooses this path over an
issue, we fill all three:
1. **Analyst:** this fork's working session, which has read the stock
   firmware. It writes plain facts to `C:\Users\russ\Documents\Projects\up-facts\<name>.md`,
   outside every repo:
   - registers, values, sequences, timings and measurements, in
     upstream's own register names;
   - no code, no stock addresses, no "as stock does";
   - what was heard or measured kept apart from inference.
2. **Fact gate:** a fresh subagent. It reads only that file and
   upstream's code, writes no code, and opens no stock firmware. It
   checks that each item is a fact, not a transcription, that every name
   exists upstream with that meaning, the arithmetic, and that an
   implementer could work from it. It writes `<name>.approved.md` and
   `<name>.review.md` with open questions.
3. The analyst answers open questions **through the gate**, which amends
   the approved file. It never answers the implementer directly.
4. **Implementer:** a fresh subagent that reads only `<name>.approved.md`
   and upstream's code.
5. The owner's description says where the facts came from (the three
   roles). The approved facts file is available to attach, so the
   maintainer can judge it.

The maintainer may still treat facts gated outside his own project as
unknown provenance; an issue is the other choice.

## Branch

- In a separate worktree from `upstream/master`, never from this fork's
  `master`, which carries everything else:
  `git worktree add ../up-<topic> -b <topic> upstream/master`. Several
  PRs can run at once: one worktree, one build folder
  (`rea\build\up-<topic>`) and one subagent each, at `-j8` apiece. The
  reviewing session creates the worktrees, so the implementers don't run
  git setup in parallel.
- Push it to `origin` (this fork). The owner opens the PR with their own
  description, or gives Claude their text to open it with:
  `gh pr create --repo jaydens-tasty-slop/rockbox --base master --head rhemz:<topic> --body-file <owner's text>`.
- Build check on a local-only copy of the branch with this fork's Windows
  build fixes (commit 8e3fe6f7aa) cherry-picked on top. The PR branch
  itself holds only the change.
- Hardware test: a local-only test branch, upstream/master with the PR
  branches merged and 8e3fe6f7aa, built and flashed with `tools/ts17`. The
  card's `.rockbox` is swapped (`flashmigrate.sh`), and k10 goes back the
  same way. Several TS17 branches can share one test image.

## Facts for the owner's description

What the owner may want to cover; the words are theirs:
- what a user sees, where, on which player;
- the cause in the code;
- what changes, and that other targets are unaffected;
- how it was tested: the build check, and on hardware, saying when the
  build that ran wasn't exactly this branch;
- where the facts came from, and that the code was written by a session
  that never read stock firmware.

## After opening

- Record the PR's URL and state in `upstream-suggestions.md` (the item's
  "Status").
- Any change to a PR's text after a hardware test is the owner's to write.
- Upstream's maintainer has so far re-implemented outside PRs in his own
  way rather than merging them; that still counts as fixed.
