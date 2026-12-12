# Plan 002: Sketch style, switchable

## Status

- **Priority**: P1
- **Effort**: L
- **Risk**: MEDIUM. It touches the render path every export goes through.
  Clean stays the default and must render byte-for-byte as before; sketch is
  a new per-layer property, so old documents reopen unchanged, except that
  a label saved in Neucha now shows in Excalifont (Neucha is gone).
- **Depends on**: 001
- **Category**: editor, rendering, fonts
- **Planned at**: 2026-11-28, owner request: "change its … excalidraw squiggle
  font/lines/squares …etc". Asked what that means, the owner chose **"Both,
  switchable"**: clean by default, plus a sketch mode (a rough.js port and
  Excalifont) switched by a key and a config setting.
- **State**: DONE 2026-11-29 (see Evidence, and Deviations for what differs
  from the design below)

## Problem

Upstream draws every shape crisply with plain Qt calls: rectangles
`painter.drawRect`/`drawRoundedRect`, ellipses `drawEllipse`, lines
`drawLine`, arrows as filled or stroked `QPainterPath`s
(`src/capture.cpp` `drawAnnotation`, about lines 800–860 at `c382a92`). Its
only hand-drawn element is the text font, Neucha (`TextFont::Neucha`, the
default, `src/capture.hpp:67,100`) on a cream pill. The owner wants an
Excalidraw look as an option: wobbly, double-stroked lines and shapes,
hachure fills and Excalidraw's handwriting font.

## Design

### Model

- `enum class DrawStyle { Clean, Sketch };` and two new `Annotation` fields:
  `DrawStyle drawStyle = DrawStyle::Clean;` and `quint32 sketchSeed = 0;`.
  Style is a **layer** property, like `textFont`, so a document can mix
  both, and a reopened or duplicated layer keeps its look.
- The seed is assigned when the layer is created (as `redactionSeed` is,
  `src/editor.cpp` `freshRedactionSeed`), kept across move/resize, and
  **refreshed on Alt+D duplicate** so a copy does not wobble identically.
- Serialised in the operation-log JSON next to `seed`
  (`src/capture.cpp` around `"seed"`, ~line 2380): `"style": "sketch"` and
  `"sketchSeed"`, written only for sketch layers so clean documents' JSON is
  unchanged. A missing key reads as clean.

### Rendering

- New `src/sketch.cpp/.hpp`: a C++ port of the parts of
  [rough.js](https://github.com/rough-stuff/rough) (MIT, Preet Shihn) that
  laqta needs: its seeded random generator (Park–Miller, so output is a pure
  function of the seed), `line` with bowing and double stroke, `rectangle`,
  `ellipse`, `linearPath`/`curve` for arrows, and the `hachure` filler. The
  file header keeps rough.js's MIT notice; add a `NOTICE.md` row. Output is
  `QPainterPath`s the existing painter strokes or fills.
- Excalidraw's defaults: roughness 1, bowing 1, double stroke on, hachure
  angle -41°, hachure gap 4× stroke width. Map laqta's `size` to rough.js's
  `strokeWidth`.
- `drawAnnotation` branches once per kind on `drawStyle`:
  - Rectangle (with rounded corners as rough `path`), Ellipse, Line: rough
    outline; filled shapes get a hachure fill plus a rough outline, as
    Excalidraw draws them.
  - Arrow: every `ArrowStyle` keeps its geometry (`makeArrowGeometry`); the
    shaft becomes a rough line or curve and the head two rough strokes.
  - Marker: rough circle, number in Excalifont.
  - Text: Excalifont by default for a sketch text layer.
  - Freehand, Highlighter, Redaction, Spotlight: unchanged (Excalidraw does
    not roughen freehand, and redaction must stay exact).
- **Determinism is the contract.** The log is the source of truth and the
  image is rebuilt from it (`docs/editing-model.md`). Sketch output must be
  identical for the same layer every time it is painted: preview, live drag
  repaint, export, reopen. No `QRandomGenerator` in the sketch path.
- **Bounds.** `annotationPaintedBounds` must grow by the sketch overshoot
  (roughness offsets plus the double stroke), or Framed and Overflow canvas
  growth and repaint damage clip the wobble. Hit-testing stays on the clean
  geometry.

### Font

- Bundle **Excalifont** (OFL-1.1, Excalidraw's handwriting font) unmodified
  in `assets/`, with its source URL and SHA-256 in `assets/FONTS.md` and its
  licence installed like the others. Prefer an official TTF/OTF. If only
  WOFF2 is published, check that Qt loads it directly
  (`QFontDatabase::addApplicationFont`) before converting anything, and
  record what was done. Fallback if Excalifont cannot be bundled cleanly:
  Virgil (OFL-1.1, Excalidraw's earlier font).
- `TextFont` becomes `{ InterDisplay, JetBrainsMono, Excalifont }`. **Neucha
  goes**: remove the asset, its licence file and its `NOTICE.md` row. A
  stored `"neucha"` in an old document reads as Excalifont.
- Default text font follows the style: Inter Display for clean, Excalifont
  for sketch. `Shift+T` still cycles all three.
- The cream pill stays the default text background in both styles (T
  toggles it, unchanged).

### Switching

- `K` (free in the editor: no `Qt::Key_K` in `src/`) toggles the style: with
  a layer selected it changes that layer (one undoable operation, like
  `Shift+T`); otherwise it sets the style for the next layers. The status
  pill names the new style; the shortcut guide and README list the key.
- Config: `[editor] style = clean | sketch` (default `clean`), read in
  `src/output-config.cpp` next to `editor/mode`. This is the one new key; its
  justification is the owner's request for a persistent choice.
- No new toolbar button (upstream's "minimally configurable" rule and the
  owner's no-clutter preference).

## Tests

- `tests/sketch-smoke.cpp`: same seed → identical paths; different seeds →
  different paths; every sketch kind's painted pixels fall inside
  `annotationPaintedBounds`; a clean document renders byte-identical to
  `main` before this plan (render a fixture with every kind and compare).
- JSON round trip of a sketch layer, and an old document without the keys
  reopening as clean.
- Editor: `K` toggles the active style and a selected layer's style, undo
  restores it; the config key sets the start style.
- Fonts: Excalifont loads; a stored `neucha` maps to Excalifont.
- `bin/test` passes (smoke + clang-tidy).

## Rejected

- **A global style setting with no per-layer field.** Changing it would
  restyle old documents on reopen, which breaks the log-as-truth rule.
- **Linking a rough.js equivalent** (there is no maintained C++ library) or
  running rough.js in a JS engine: a new dependency against upstream's "lean,
  learned dependencies" principle.
- **Roughening freehand**: Excalidraw does not; the pen already has its own
  smoothing.
- **Keeping Neucha as a fourth font**: two handwriting fonts with one
  purpose.

## Owner checks

- The look at 1× and 1.25× scale on IO, compared with excalidraw.com.
- Whether `K` is the right key.

## Deviations

- **Curved and double arrows draw their shaft with rough.js's `path()`**, the
  quadratic `M start Q control end` raised to a cubic as path-data-parser
  does, not with `curve()`. `curve()` through points sampled off the
  quadratic kinked near the ends with few points and wobbled all along with
  many (both looked at in the sample sheets). `curve()` is therefore not
  ported; `line`, `linearPath`, `rectangle`, `ellipse`, `path` (lines and
  cubics) and the hachure filler are.
- **Stroke width is half the clean pen** (`max(1, size / 2)`): Excalidraw's
  "bold" at the default size 4 (stroke 2, hachure weight 1, gap 8). A wider
  ratio (0.6) looked closer to the clean weight but pushed the hachure weight
  past 1 px, off Qt's thin-line path: the 50-layer paint below went from
  5.0 ms to 18.5 ms (0.55: 21.8 ms, 0.75: 15.4 ms).
- **Marker**: rough.js's "solid" ellipse fill (a second rough pass, filled
  non-zero as rough.js's canvas does) under a rough outline in the layer's
  colour, number in white Excalifont. The clean marker's white ring is not
  drawn; Excalidraw has no counter to copy.
- **Rounded rectangle fill polygon**: rough.js flattens the SVG path with
  points-on-path; laqta flattens the same clean outline with
  `QPainterPath::toFillPolygon()`. Neither draws a random number, so the
  hachure stays deterministic; only the polygon's vertex spacing differs.
- **K and text**: K also restyles a selected label; one in its style's own
  face (Inter Display for clean, Excalifont for sketch) moves to the other
  style's face, one given another face with Shift+T keeps it. K restyles
  every selected layer that has a sketch look as one patch; with only pen,
  highlighter, redaction or spotlight layers selected it changes nothing and
  says so.
- **Shift+T order** is Inter Display, Excalifont, JetBrains Mono: upstream's
  cycle with Excalifont in Neucha's place.
- **A clean layer has seed 0.** The seed is drawn when a layer becomes
  sketch (created, toggled, duplicated) and dropped when it turns clean, so
  the log round-trips exactly without writing anything for clean layers.
- **Repaint damage** for a sketch layer is its painted-bounds rectangle,
  not the clean outline strips the editor uses for hollow shapes.
- The smoke suite gained `--sketch-checks` to run only the sketch checks.

## Review

Sonnet reviewed PR #2 at `9229c45`: nothing blocking. It diffed the port
against rough.js 4.6.6 (`56a2762`), probed degenerate bounds, checked the
seed through undo, duplicate and text edits, the font hash against
excalidraw/excalidraw `b479f3b`, and the licences. Fixed in the same PR:

- **OCR's drag frame wobbled** while sketch was active: `dragShapeKind`
  maps the OCR tool to a rectangle preview (`src/editor.cpp`, the preview
  branch). The preview now skips the sketch style for OCR.
- **`K` with nothing selected discarded a Shift+T face** for the next
  label; it now follows the style only from the old style's default face
  (new check in `tests/sketch-smoke.cpp`, which fails without the fix).
- **A failed font load exited silently**: `main()` now says why (WOFF2
  needs a FreeType with Brotli), and `docs/dependencies.md` records it.
- README's "a sketch never changes once drawn" was too strong (resizing or
  restyling draws a new wobble); the Risk line now says plainly that Neucha
  labels show in Excalifont; `docs/editing-model.md` describes the seed.

Left as they are: the golden digests may need re-recording after a Qt
rasteriser change (Evidence says how to check first); the generous hit
tolerance around sketch arrows; the marker preview's darker rim at preview
opacity; a hand-edited log without `sketchSeed` (seed 0 reads as 1); sketch
arrows not scaling their stroke with zoom (the same at every zoom by design).

## Evidence

- **Excalifont**: Excalidraw publishes no TTF/OTF; current `main` splits
  the face into seven WOFF2 subsets
  (`packages/excalidraw/fonts/Excalifont/index.ts`). The whole face, version
  1.000, is in one file up to commit `b479f3bd6553be5730e3b60beb8eee5bd9905b37`
  (`packages/excalidraw/fonts/woff2/Excalifont/Excalifont-Regular.woff2`,
  52,296 bytes, SHA-256
  `ee41ec4c06bfa0728665499de6f4b4019e7953119ab20b5aeb5917f1609c3b2a`); the
  split came in `61623bbeba` ("new fonts structure"). A probe against Qt
  6.12.0 on Arch loaded it as is: `addApplicationFont` returned id 0,
  family `Excalifont`, exact match, glyphs for `A` and `Ж`. It is bundled
  unconverted. Coverage (fc-scan): Basic Latin, Latin-1, Latin Extended-A,
  Greek (no U+03A9), Cyrillic. Virgil was not needed.
- **rough.js source** read from a clone of rough-stuff/rough at `56a2762`
  (4.6.6) and pshihn/hachure-fill 0.5.2; Excalidraw's options from
  `packages/element/src/shape.ts` (`generateRoughOptions`,
  `adjustRoughness`, arrowhead line options). The generator matches rough.js
  bit for bit: `tests/sketch-smoke.cpp` checks seed 1's first two values,
  48271 / 2^31 and 182605793 / 2^31.
- **Clean renders are byte-identical to before.** A scratch probe built from
  `git archive 71985de` rendered a fixture of every kind (four arrow styles
  and a bent double, line, pen, highlighter, plain/rounded/filled rectangle,
  hollow/filled ellipse, solid/pixelated redaction, two spotlights, marker,
  three text layers in JetBrains Mono and Inter Display) four ways: plain,
  on the Slate backdrop (Framed), painted at editor scale 0.5, and its
  painted bounds; plus all font-free layers in one Aurora/Overflow document
  and the SHA-256 of the whole fixture's saved operation log (5,239 bytes).
  The same fixture, copied verbatim into `tests/sketch-smoke.cpp`, prints
  identical digests for all 21 cases, font cases included
  (`LAQTA_PRINT_CLEAN_DIGESTS=1 build/laqta_tests --sketch-checks`, diffed
  with the probe's output: no difference). The test asserts the digests of
  the font-free cases, every non-text bound, the combined document and the
  log; text and marker pixels depend on the machine's FreeType and on the
  system's Noto Sans (the clean marker's face), which CI does not install.
  A Qt upgrade that changes raster output would change these digests; check
  such a change against a build of the old tree before re-recording them.
- **Bounds**: every sketch kind, ten seeds and sizes 2, 4, 7 and 12, paints
  only inside `annotationPaintedBounds()` rounded out to whole pixels, as
  canvas growth and damage use it. At pixel precision Qt's antialiasing
  touched a pixel 0.46 px past the exact bound (alpha 4) for a 1 px pen, so
  the check uses the aligned rectangle, which is what both consumers read.
- **Speed** (`checkSpeed`, best of five, 50 layers of five kinds, a third
  filled, onto 1920x1080): clean 1.03 ms, sketch 5.02 ms;
  `captureCanvasRect` over the same layers: clean 0.003 ms, sketch 0.10 ms.
  No cache: the sketch is rebuilt on every paint, which keeps it a pure
  function of the layer.
- **Look**: clean and sketch sample sheets at 1x and 2x
  (`build/smoke-output/capture-sketch-sheet@{1,2}x.png`, written by the
  suite) were compared by eye with Excalidraw's look: rough double strokes,
  overlapping ellipse closure, -41 degree hachure, open arrowheads,
  Excalifont labels on the cream pill.
- `LANG=en_US.UTF-8 bin/test` at `41aabc0`:
  `1/2 Test #1: laqta_tests ...... Passed 32.27 sec`,
  `2/2 Test #2: laqta_lint ...... Passed 44.47 sec`,
  `100% tests passed out of 2`.
