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
- **One rename definition**: `tools/rename-upstream.sh` renames two files
  (`omasnap.desktop`, `omasnap.svg`) and every tracked upstream text file
  (`omasnap`/`Omasnap`/`OMASNAP` → `laqta`/`Laqta`/`LAQTA`, and the shared
  memory name `/omarchy-capture-` → `/laqta-capture-`). It keeps upstream's
  `LICENSE`, the font licences, links to omacom/omasnap, the demo media
  (`assets/omasnap.*`, upstream's recording), the README credit link and the
  project history line. It never touches the fork's own files (`plans/`,
  `NOTICE.md`, `packaging/`, `CLAUDE.md`, `tools/`), which name Omasnap on
  purpose. Running it twice changes nothing.
- **Own package recipe**: `packaging/PKGBUILD` is a copy of omarchy-pkgs'
  `pkgbuilds/omasnap/PKGBUILD` (pkgver 1.26.3, pkgrel 3, fetched 2026-11-28)
  changed to build the checkout it sits in. Both workflows source it instead
  of downloading Omarchy's (`.github/workflows/test.yml`, `release.yml`):
  upstream's CI fetched the recipe by repository name, which 404s after a
  rename.
- **Syncing upstream** (AGENTS.md, "Syncing upstream"): branch from
  `upstream/main`, run the rename script, commit, merge `origin/main` into it,
  and merge that PR with a merge commit so git records what is in.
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

## Evidence

- Baseline before any change: `bin/test` on upstream `c382a92`:
  `omasnap_tests` passed (25.0 s), `omasnap_lint` passed (29.9 s).
- After the rename, from a clean `build/`: `laqta_tests` passed (24.9 s),
  `laqta_lint` passed (33.5 s); `build/laqta --version` prints `laqta 1.26.3`
  (upstream's nearest tag, as AGENTS.md says).

## Follow-ups

- Plan 002 (sketch style), plan 003 (Omarchy calls inside the program).
- haseen: install laqta instead of Omasnap (the layer rule's namespace becomes
  `^laqta$`, haseen's Omasnap launcher library, the PRINT bind, a
  migration). That is a haseen plan and needs the owner's approval of the
  default.
