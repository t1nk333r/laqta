# Bundled annotation fonts

Laqta bundles its annotation faces so saved captures render identically on
every Omarchy installation.

- `JetBrainsMono-Regular.ttf` is the unmodified Regular face from JetBrains
  Mono v2.304's official release archive:
  <https://github.com/JetBrains/JetBrainsMono/releases/download/v2.304/JetBrainsMono-2.304.zip>.
  The archive SHA-256 is
  `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf`;
  the extracted font SHA-256 is
  `a0bf60ef0f83c5ed4d7a75d45838548b1f6873372dfac88f71804491898d138f`.
  Its license is `JetBrainsMono-OFL.txt`.
- `InterDisplay-SemiBold.ttf` is the unmodified SemiBold face from Inter
  v4.1's official release archive:
  <https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip>.
  The archive SHA-256 is
  `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e`;
  the extracted font SHA-256 is
  `0310d7a325896129730c6c8cf9a6e0f81ee258bedf77b1ff059b2a7b75f74e02`.
  It is the default text face (clean style), and its license is
  `Inter-OFL.txt`.
- `Excalifont-Regular.woff2` is Excalidraw's handwriting face (version
  1.000), unmodified, from the official Excalidraw repository at commit
  `b479f3bd6553be5730e3b60beb8eee5bd9905b37`, the last commit that carried the
  whole face in one file:
  <https://github.com/excalidraw/excalidraw/blob/b479f3bd6553be5730e3b60beb8eee5bd9905b37/packages/excalidraw/fonts/woff2/Excalifont/Excalifont-Regular.woff2>.
  Later commits split it into seven subsets by Unicode range, and no TTF or
  OTF is published. Its SHA-256 is
  `ee41ec4c06bfa0728665499de6f4b4019e7953119ab20b5aeb5917f1609c3b2a`.
  Qt loads the WOFF2 directly (`QFontDatabase::addApplicationFont`, through
  FreeType's Brotli support), so it is bundled as published rather than
  converted. It covers Basic Latin, Latin-1, Latin Extended-A, Greek and
  Cyrillic; other scripts fall back to system fonts. It is the sketch style's
  default text face (plan 002), and its license is `Excalifont-OFL.txt`, the
  copyright and license from the font's own name table.
