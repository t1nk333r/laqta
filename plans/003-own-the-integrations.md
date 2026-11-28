# Plan 003: Own the desktop integrations

## Status

- **Priority**: P2
- **Effort**: M
- **Risk**: LOW–MEDIUM. Notifications, OCR language and theme colours change
  where they come from.
- **Depends on**: 001
- **Category**: integration
- **Planned at**: 2026-11-28, follows the owner's aim "I want their workflow
  but I don't want to rely on them"
- **State**: PLANNED (not started; scope to be confirmed by the owner)

## Problem

After plan 001 the program still calls Omarchy by name at run time
(`git grep` at `c382a92`, renamed tree):

- `omarchy-notification-send` for the saved-capture notification and its
  actions (`src/capture.cpp:2874`, `src/capture.hpp:473-489`,
  `src/cli-path.cpp:97`);
- `omarchy-i18n` for the toast's wording (`src/capture.cpp:2793-2798`);
- `OMARCHY_OCR_LANGS` as the OCR language fallback (`src/capture.cpp:2752`);
- the palette from `~/.local/state/omarchy/current/theme`
  (`src/chrome-theme.cpp:261`).

haseen answers the two commands with its own scripts (haseen plan 093), so
laqta works on haseen today, but only through Omarchy's names.

## Direction (to confirm)

- Notifications: `notify-send` (libnotify) with actions as the default,
  `omarchy-notification-send` only when present.
- Wording: laqta's own strings; drop the `omarchy-i18n` call.
- Theme: a search list: `LAQTA_THEME_DIR`, then
  `~/.local/state/haseen/current/theme`, then Omarchy's path.
- OCR: `LAQTA_OCR_LANGS`, then the existing fallbacks.
