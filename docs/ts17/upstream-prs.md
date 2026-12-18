# Sending a change upstream (jaydens-tasty-slop/rockbox)

This is how this fork turns an item from `upstream-suggestions.md` into a
pull request upstream. The first one was "ts17: build the database without
a reboot" (jaydens-tasty-slop/rockbox#35, 2026-12-18). Only with the
owner's go for each PR.

## Rules that come from upstream's AGENTS.md

- **Clean room.** A session that has read stock firmware or its
  disassembly must never write or edit upstream code. This fork's working
  sessions have read it. So the code, the commits and the push are done
  by a **fresh implementer session** (a subagent or a new session) whose
  brief holds only Rockbox facts:
  - the bug, as seen in Rockbox's code and on the player;
  - which files and defines are involved;
  - the description text.

  The brief tells it what it must not open: `rea\` (dumps, Ghidra, the old
  port) except the toolchain, and this fork's `docs/ts17/` and
  `tools/ts17/`. Hardware facts that came from stock firmware never go in
  a brief. They go to upstream as an issue for its analyst and fact gate.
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
  player, then mark it ready.

## Branch

- In a separate worktree from `upstream/master`, never from this fork's
  `master`, which carries everything else:
  `git worktree add ../rockbox-upstream-pr -b <topic> upstream/master`.
- Push it to `origin` (this fork), then open the PR:
  `gh pr create --repo jaydens-tasty-slop/rockbox --base master --head rhemz:<topic> --draft`.
- Build check on a local-only copy of the branch with this fork's Windows
  build fixes (commit 8e3fe6f7aa) cherry-picked on top. The PR branch
  itself holds only the change.

## Description template

Short Markdown in plain sentences: no headings beyond these bold leads,
and no bullet lists unless there are several separate items. The
maintainer's own style is a few short paragraphs ending with "Tested
on ...".

```
<One or two sentences: what the user sees, where (menu path), on which player.>

**Cause.** <The mechanism, naming the code (file/function/define); why
this player and not others.>

**Change.** <What the PR does and where; which other targets are affected
(normally none: byte-identical); what is deliberately left out and why.>

**Testing.** <Build check (compiler, what built). Hardware: what was seen
before and after, on which player; say plainly if anything is still
pending (and keep the PR a draft until it isn't). If the build that ran on
the player isn't this branch (say, the fork's build on an older upstream
base), say so, and name what was checked by the build only.>

**Provenance.** <Where the facts came from (Rockbox code, measurements);
"written by a session that has not read stock firmware".>
```

## After opening

- Record the PR's URL and state in `upstream-suggestions.md` (the item's
  "Status").
- Once the owner's hardware test passes, edit the Testing paragraph
  (`gh pr edit --body-file`) to give only what the owner saw, and mark the
  PR ready (`gh pr ready`) unless the owner already has.
- Upstream's maintainer has so far re-implemented outside PRs in his own
  way rather than merging them; that still counts as fixed.
