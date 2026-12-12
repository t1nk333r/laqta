/**
 * @fileoverview The sketch look (plan 002): hand-drawn geometry ported from
 * rough.js, and how laqta's layers are drawn with it, adapted from Excalidraw.
 *
 * The geometry in namespace `rough` is a C++ port of parts of rough.js 4.6.6
 * (https://github.com/rough-stuff/rough, commit 56a2762) and of its
 * hachure-fill 0.5.2 dependency (https://github.com/pshihn/hachure-fill).
 *
 * How layers map onto it (roughness, adjustRoughness, generateRoughOptions,
 * the rounded-rectangle path and the arrowheads) is adapted from Excalidraw
 * (https://github.com/excalidraw/excalidraw, packages/element/src/shape.ts).
 *
 * rough.js: Copyright (c) 2019 Preet Shihn.
 * hachure-fill: Copyright (c) 2023 Preet Shihn.
 * Excalidraw: Copyright (c) 2020 Excalidraw.
 * All three are distributed under the MIT License:
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */
#pragma once

#include "capture.hpp"

#include <optional>

#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QVector>

class QPainter;

namespace rough {

/** rough.js's seeded Park-Miller generator. A sketch is a pure function of
 *  its seed: no other source of randomness enters the sketch path. */
class Random {
public:
  explicit Random(quint32 seed) : state_(seed) {}
  /** Next value in [0, 1). */
  [[nodiscard]] qreal next();

private:
  quint32 state_;
};

/** rough.js's ResolvedOptions, reduced to the fields laqta uses, with
 *  rough.js's defaults. */
struct Options {
  qreal maxRandomnessOffset = 2.0;
  qreal roughness = 1.0;
  qreal bowing = 1.0;
  qreal strokeWidth = 1.0;
  qreal curveFitting = 0.95;
  qreal curveTightness = 0.0;
  qreal curveStepCount = 9.0;
  qreal hachureAngle = -41.0;
  /** Negative means four stroke widths. */
  qreal hachureGap = -1.0;
  /** Negative means half a stroke width. */
  qreal fillWeight = -1.0;
  bool disableMultiStroke = false;
  bool disableMultiStrokeFill = false;
  bool preserveVertices = false;
  /** Zero would make rough.js fall back to Math.random(); laqta never draws
   *  with it, so a zero seed is replaced by a fixed one. */
  quint32 seed = 1;
  /** Created from `seed` on first use, as rough.js does. */
  std::optional<Random> randomizer = std::nullopt;
};

/** One drawable's op sets: `stroke` ("path") is stroked at the stroke width,
 *  `hachure` ("fillSketch") at the fill weight, and `solid` ("fillPath") is
 *  filled. */
struct Drawable {
  QPainterPath stroke;
  QPainterPath hachure;
  QPainterPath solid;
};

/** A piece of an SVG-like path for path(): a line or a cubic Bezier to `end`. */
struct PathSegment {
  bool cubic = false;
  QPointF control1;
  QPointF control2;
  QPointF end;
};

[[nodiscard]] QPainterPath line(const QPointF &from, const QPointF &to,
                                Options options);
[[nodiscard]] QPainterPath linearPath(const QVector<QPointF> &points,
                                      bool close, Options options);
[[nodiscard]] Drawable rectangle(const QRectF &rect, bool hachureFill,
                                 Options options);
/** `solidFill` follows rough.js's "solid" fill style, `hachureFill` its
 *  "hachure" one; at most one should be set. */
[[nodiscard]] Drawable ellipse(const QPointF &center, qreal width,
                               qreal height, bool hachureFill, bool solidFill,
                               Options options);
/** rough.js's path() for a path of lines and cubics starting at `start`.
 *  `fillPolygon` is the flattened outline its hachure fill covers. */
[[nodiscard]] Drawable path(const QPointF &start,
                            const QVector<PathSegment> &segments,
                            const QVector<QPointF> &fillPolygon,
                            bool hachureFill, Options options);
/** hachure-fill's scan lines across `polygons` at `angle` degrees. */
[[nodiscard]] QVector<QLineF> hachureLines(QVector<QVector<QPointF>> polygons,
                                           qreal gap, qreal angle,
                                           qreal stepOffset = 1.0);

} // namespace rough

/** Whether a layer kind has a sketch outline. Text takes the sketch font
 *  instead, and freehand, highlighter, redaction and spotlight never change
 *  (redaction must stay exact; Excalidraw does not roughen freehand). */
[[nodiscard]] bool sketchDrawsKind(Annotation::Kind kind);
/** Whether `K` may change a layer kind's style: the outlined kinds and text. */
[[nodiscard]] bool sketchStyleApplies(Annotation::Kind kind);
/** True when the layer is painted by paintSketchAnnotation(). */
[[nodiscard]] bool paintsSketch(const Annotation &annotation);
/** Default typeface for a new label in a style. */
[[nodiscard]] TextFont defaultTextFont(DrawStyle style);
/** Lowercase style name, as the operation log and the config spell it. */
[[nodiscard]] QString drawStyleName(DrawStyle style);
/** Paints a sketch layer: rough outline, hachure or solid fill, and for a
 *  marker its number in Excalifont. Requires paintsSketch(). */
void paintSketchAnnotation(QPainter &painter, const Annotation &annotation);
/** Everything paintSketchAnnotation() can touch, antialiasing included. */
[[nodiscard]] QRectF sketchPaintedBounds(const Annotation &annotation);

/** An arrow's sketch skeleton, from the same geometry as its clean form:
 *  a straight or quadratic shaft ending at the tip, and each head as two
 *  wings drawn to their tip. Defined in capture.cpp beside the arrow
 *  geometry it reads. Empty `heads` means the arrow is too short to draw. */
struct SketchArrowFrame {
  bool curved = false;
  QPointF control;
  struct Head {
    QPointF tip;
    QPointF leftWing;
    QPointF rightWing;
  };
  QVector<Head> heads;
};
[[nodiscard]] SketchArrowFrame sketchArrowFrame(const Annotation &annotation);
