# Notices

Laqta is MIT-licensed (`LICENSE`). It contains work from these projects:

| Project | Licence | What laqta uses | Where |
|---|---|---|---|
| [Omasnap](https://github.com/omacom/omasnap), Tobi Lütke and contributors | MIT | the whole application, forked at upstream `c382a92` (v1.26.3 and later) | everything not listed below |
| JetBrains Mono, Inter Display | OFL-1.1 | bundled annotation and chrome fonts, unmodified | `assets/`, see `assets/FONTS.md` |
| [Excalifont](https://github.com/excalidraw/excalidraw), Excalidraw | OFL-1.1 | the sketch style's handwriting font, unmodified (plan 002) | `assets/Excalifont-Regular.woff2`, see `assets/FONTS.md` |
| [rough.js](https://github.com/rough-stuff/rough) 4.6.6, Preet Shihn | MIT | hand-drawn geometry ported to C++: seeded random, lines, rectangles, ellipses, paths, hachure (plan 002) | `src/sketch.cpp`, notice in `src/sketch.hpp` |
| [hachure-fill](https://github.com/pshihn/hachure-fill) 0.5.2, Preet Shihn | MIT | rough.js's hachure scan lines, ported to C++ (plan 002) | `src/sketch.cpp`, notice in `src/sketch.hpp` |
| [Excalidraw](https://github.com/excalidraw/excalidraw), Excalidraw and contributors | MIT | the sketch style's look: its rough options (`adjustRoughness`, `generateRoughOptions`), rounded-rectangle path and arrowheads from `packages/element/src/shape.ts`, adapted to C++ (plan 002) | `src/sketch.cpp`, notice in `src/sketch.hpp` |
| [Lucide](https://lucide.dev) | ISC | pin icon geometry | `src/icons.cpp`, `assets/Lucide-ISC.txt` |
