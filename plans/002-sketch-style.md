# Plan 002: Sketch style, switchable

## Status

- **Priority**: P1
- **Effort**: L
- **Risk**: MEDIUM. It touches the render path every export goes through.
  Clean stays the default and must render byte-for-byte as before; sketch is
  a new per-layer property, so old documents reopen unchanged.
- **Depends on**: 001
- **Category**: editor, rendering, fonts
- **Planned at**: 2026-11-28, owner request: "change its … excalidraw squiggle
  font/lines/squares …etc". Asked what that means, the owner chose **"Both,
  switchable"**: clean by default, plus a sketch mode (a rough.js port and
  Excalifont) switched by a key and a config setting.
- **State**: PLANNED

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
