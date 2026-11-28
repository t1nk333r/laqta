# Plan 001: Fork Omasnap as Laqta

## Status

- **Priority**: P1
- **Effort**: S
- **Risk**: LOW. A rename: every path, window class, config key and
  environment variable changes name, and nothing else changes behaviour.
- **Depends on**: none
- **Category**: fork, packaging
- **Planned at**: 2026-11-28, owner request: "Create a project to fork omasnap
  and change its name". Name: laqta (لقطة, "a shot"), chosen over lamha and
  laqtah. Public GitHub fork.
- **State**: DONE 2026-11-28

## Problem

haseen installs Omasnap (`[omarchy]/omasnap` 1.25.0-1, `pacman -Qi omasnap`)
as its screenshot tool, and `[omarchy]` is its only source
(`share/haseen/layers/desktop/packages.txt:35` in haseen). The owner wants
Omarchy's workflow without relying on Omarchy, and wants to change Omasnap's
look (plan 002), which a vendor package does not allow.

## Decision

- GitHub fork of omacom/omasnap named `t1nk333r/laqta`, forked at upstream
  `c382a92` (2026-11-24). The `upstream` remote points at omacom/omasnap.
- **One rename definition**: `tools/rename-upstream.sh` renames every
  tracked path named after upstream (today `omasnap.desktop` and
  `omasnap.svg`) and every tracked upstream text file
  (`omasnap`/`Omasnap`/`OMASNAP` → `laqta`/`Laqta`/`LAQTA`, and the shared
  memory name `/omarchy-capture-` → `/laqta-capture-`). It keeps upstream's
  `LICENSE`, the font licences, links to omacom/omasnap, the demo media
  (`assets/omasnap.*`, upstream's recording), the README credit link and the
  project history line. It never touches the fork's own files (`plans/`,
  `NOTICE.md`, `packaging/`, `CLAUDE.md`, `tools/`), which name Omasnap on
  purpose. Running it twice changes nothing.
- **Own package recipe**: `packaging/PKGBUILD` is a copy of omarchy-pkgs'
  `pkgbuilds/omasnap/PKGBUILD` (at its pkgver 1.26.3, pkgrel 3, fetched
  2026-11-28) changed to build the checkout it sits in, with a `pkgver()`
  from laqta's tags and Lucide's ISC licence added to `license`. Both workflows source it instead
  of downloading Omarchy's (`.github/workflows/test.yml`, `release.yml`):
  upstream's CI fetched the recipe by repository name, which 404s after a
  rename.
- **Syncing upstream** (AGENTS.md, "Syncing upstream"): branch from
  `upstream/main`, run the rename script, commit, merge `origin/main` into it,
  and merge that PR with a merge commit so git records what is in.
- **Versions**: laqta's tags are `laqta-v<version>`, from `laqta-v0.1.0`.
  The fork carries upstream's `v1.*` tags (GitHub copies them), so CMake's
  `git describe`, `pkgver()` and the release workflow match only `laqta-v*`.
  A build before the first tag reports `dev` (CMake) and
  `0.0.0.r<commits>.g<hash>` (pkgver), both older than `0.1.0` for pacman
  (`vercmp 0.0.0.r5.gabc 0.1.0.r0.g2fcaaa0` → -1).
- `LICENSE` keeps upstream's notice and adds the fork's line; `NOTICE.md`
  lists the sources.
- Branch protection on `main`: the `Build and test` check, up to date,
  admins included, no force pushes or deletion. Linear history is **not**
  required, because upstream syncs need merge commits.

## Rejected

- **Renaming only user-facing names** (binary, desktop file, config) and
  leaving the CMake targets and test variables as `omasnap_*`. Fewer
  conflicts on a naive merge, but a half-renamed tree; the rename script plus
  the sync procedure removes the conflict cost instead.
- **Keeping a compatibility read of the old `omasnap.conf`.** Upstream's own
  rule is no compatibility shims (AGENTS.md, "No backwards compatibility"),
  and the owner's machine has no such file (`ls ~/.config/omasnap`: no such
  file, 2026-11-28).
- **Vendoring into haseen.** Omasnap is about 42k lines of C++/Qt (`wc -l`
  over `src` and `tests`), a separate program with its own CI, and haseen's
  rules keep third-party code out of its tree.

- **Plain `v0.1.0` tags** next to upstream's `v1.*`: `git describe` picked
  `v1.26.3` before the first laqta tag and `0.1.0` after it, which pacman
  reads as a downgrade (`vercmp 0.1.0 1.26.3.r1.g2fcaaa0` → -1), and a later
  upstream sync would make a newer `v1.x` the nearest tag again (review of
  PR #1).
- **Continuing upstream's numbers** (`v1.27.0` onward): collides with
  upstream's own future tags.
- **`epoch=1`**: fixes pacman's ordering but not `git describe` flipping
  between the two tag lines.

## Review

Sonnet reviewed PR #1 at `2fcaaa0`: no blocking defects; the rename,
runtime names (app id, layer namespace, desktop file, shared memory, config
path), CI sourcing with `startdir` unset and privacy were checked. Fixed in
the same PR: the sync procedure ran a script upstream's tree does not have
(step 2 now checks it out from `origin/main`); the version trap above; a
dead `pkgver()` fallback; the script renaming only two named files (it now
renames every tracked path named after upstream); this plan's PKGBUILD
version claim; the missing ISC licence; `release.yml` firing on any `v*`
tag.

## Evidence

- Baseline before any change: `bin/test` on upstream `c382a92`:
  `omasnap_tests` passed (25.0 s), `omasnap_lint` passed (29.9 s).
- After the rename, from a clean `build/`: `laqta_tests` passed (24.9 s),
  `laqta_lint` passed (33.5 s); `build/laqta --version` printed
  `laqta 1.26.3` (upstream's nearest tag) before the versioning fix above.
- The fixed script on a fresh `upstream/main` worktree: identical tree after
  one and two runs (`7b633d4…`), differing from this branch only in the
  fork's hand-edited and added files.
- `pkgver()`: `0.0.0.r364.g2fcaaa0` without a laqta tag, `0.1.0.r0.g2fcaaa0`
  with a local `laqta-v0.1.0` (deleted after the check, never pushed).

## Follow-ups

- Plan 002 (sketch style), plan 003 (Omarchy calls inside the program).
- haseen: install laqta instead of Omasnap (the layer rule's namespace becomes
  `^laqta$`, haseen's Omasnap launcher library, the PRINT bind, a
  migration). That is a haseen plan and needs the owner's approval of the
  default.
