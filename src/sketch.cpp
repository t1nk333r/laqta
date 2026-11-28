/**
 * @fileoverview The sketch look (plan 002). Namespace `rough` ports parts of
 * rough.js 4.6.6 and hachure-fill 0.5.2. The rest maps laqta's layers onto
 * it the way Excalidraw maps its elements (packages/element/src/shape.ts):
 * roughness 1, bowing 1, double strokes, vertices preserved, hachure at -41
 * degrees with a gap of four stroke widths. sketch.hpp carries all three MIT
 * notices.
 */
#include "sketch.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPen>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace rough {

qreal Random::next() {
  // Math.imul(48271, seed) keeps the low 32 bits, and rough.js then masks to
  // 31 of them; unsigned wraparound gives the same bits.
  state_ *= 48271U;
  return static_cast<qreal>(state_ & 0x7fffffffU) / 2147483648.0;
}

namespace {

constexpr qreal kPi = std::numbers::pi_v<qreal>;

/** rough.js's random(ops): the generator starts at the seed on first use. */
qreal random(Options &options) {
  if (!options.randomizer)
    options.randomizer.emplace(options.seed == 0 ? 1U : options.seed);
  return options.randomizer->next();
}

qreal offset(qreal min, qreal max, Options &options, qreal roughnessGain = 1.0) {
  return options.roughness * roughnessGain *
         ((random(options) * (max - min)) + min);
}

qreal offsetOpt(qreal amount, Options &options, qreal roughnessGain = 1.0) {
  return offset(-amount, amount, options, roughnessGain);
}

/** JavaScript's Math.round: halves round towards positive infinity. */
qreal jsRound(qreal value) { return std::floor(value + 0.5); }

// Argument evaluation order is unspecified in C++, unlike JavaScript, so
// every random draw below is sequenced into its own statement in the order
// rough.js makes it.
void lineOps(QPainterPath &path, qreal x1, qreal y1, qreal x2, qreal y2,
             Options &options, bool move, bool overlay) {
  const qreal lengthSq = ((x1 - x2) * (x1 - x2)) + ((y1 - y2) * (y1 - y2));
  const qreal length = std::sqrt(lengthSq);
  qreal roughnessGain = 1.0;
  if (length < 200.0)
    roughnessGain = 1.0;
  else if (length > 500.0)
    roughnessGain = 0.4;
  else
    roughnessGain = (-0.0016668 * length) + 1.233334;

  qreal maxOffset = options.maxRandomnessOffset;
  if ((maxOffset * maxOffset * 100.0) > lengthSq)
    maxOffset = length / 10.0;
  const qreal halfOffset = maxOffset / 2.0;
  const qreal divergePoint = 0.2 + (random(options) * 0.2);
  qreal midDispX = options.bowing * options.maxRandomnessOffset * (y2 - y1) / 200.0;
  qreal midDispY = options.bowing * options.maxRandomnessOffset * (x1 - x2) / 200.0;
  midDispX = offsetOpt(midDispX, options, roughnessGain);
  midDispY = offsetOpt(midDispY, options, roughnessGain);
  const qreal jitterRange = overlay ? halfOffset : maxOffset;
  const auto jitter = [&] {
    return offsetOpt(jitterRange, options, roughnessGain);
  };
  const bool preserveVertices = options.preserveVertices;
  if (move) {
    // The underlay's start draws offsetOpt(offset) and the overlay's
    // randomHalf(): the same as jitter() for each.
    const qreal moveX = x1 + (preserveVertices ? 0.0 : jitter());
    const qreal moveY = y1 + (preserveVertices ? 0.0 : jitter());
    path.moveTo(moveX, moveY);
  }
  const qreal c1x = midDispX + x1 + ((x2 - x1) * divergePoint) + jitter();
  const qreal c1y = midDispY + y1 + ((y2 - y1) * divergePoint) + jitter();
  const qreal c2x = midDispX + x1 + (2.0 * (x2 - x1) * divergePoint) + jitter();
  const qreal c2y = midDispY + y1 + (2.0 * (y2 - y1) * divergePoint) + jitter();
  const qreal endX = x2 + (preserveVertices ? 0.0 : jitter());
  const qreal endY = y2 + (preserveVertices ? 0.0 : jitter());
  path.cubicTo(c1x, c1y, c2x, c2y, endX, endY);
}

void doubleLine(QPainterPath &path, qreal x1, qreal y1, qreal x2, qreal y2,
                Options &options, bool filling = false) {
  const bool singleStroke =
      filling ? options.disableMultiStrokeFill : options.disableMultiStroke;
  lineOps(path, x1, y1, x2, y2, options, true, false);
  if (singleStroke)
    return;
  lineOps(path, x1, y1, x2, y2, options, true, true);
}

void curveOps(QPainterPath &path, const QVector<QPointF> &points,
              Options &options) {
  const qsizetype count = points.size();
  if (count > 3) {
    const qreal s = 1.0 - options.curveTightness;
    path.moveTo(points.at(1));
    for (qsizetype index = 1; index + 2 < count; ++index) {
      const QPointF &previous = points.at(index - 1);
      const QPointF &current = points.at(index);
      const QPointF &next = points.at(index + 1);
      const QPointF &after = points.at(index + 2);
      const QPointF control1(
          current.x() + ((s * next.x()) - (s * previous.x())) / 6.0,
          current.y() + ((s * next.y()) - (s * previous.y())) / 6.0);
      const QPointF control2(
          next.x() + ((s * current.x()) - (s * after.x())) / 6.0,
          next.y() + ((s * current.y()) - (s * after.y())) / 6.0);
      path.cubicTo(control1, control2, next);
    }
  } else if (count == 3) {
    path.moveTo(points.at(1));
    path.cubicTo(points.at(1), points.at(2), points.at(2));
  } else if (count == 2) {
    lineOps(path, points.at(0).x(), points.at(0).y(), points.at(1).x(),
            points.at(1).y(), options, true, true);
  }
}

QPointF jittered(const QPointF &point, qreal amount, Options &options) {
  const qreal x = point.x() + offsetOpt(amount, options);
  const qreal y = point.y() + offsetOpt(amount, options);
  return {x, y};
}

struct EllipseParams {
  qreal rx = 0.0;
  qreal ry = 0.0;
  qreal increment = 0.0;
};

EllipseParams generateEllipseParams(qreal width, qreal height,
                                    Options &options) {
  const qreal psq = std::sqrt(
      kPi * 2.0 *
      std::sqrt((std::pow(width / 2.0, 2) + std::pow(height / 2.0, 2)) / 2.0));
  const qreal stepCount = std::ceil(
      std::max(options.curveStepCount,
               (options.curveStepCount / std::sqrt(200.0)) * psq));
  EllipseParams params;
  params.increment = (kPi * 2.0) / stepCount;
  params.rx = std::abs(width / 2.0);
  params.ry = std::abs(height / 2.0);
  const qreal curveFitRandomness = 1.0 - options.curveFitting;
  params.rx += offsetOpt(params.rx * curveFitRandomness, options);
  params.ry += offsetOpt(params.ry * curveFitRandomness, options);
  return params;
}

std::pair<QVector<QPointF>, QVector<QPointF>>
computeEllipsePoints(qreal increment, qreal cx, qreal cy, qreal rx, qreal ry,
                     qreal amount, qreal overlap, Options &options) {
  QVector<QPointF> corePoints;
  QVector<QPointF> allPoints;
  const auto onEllipse = [&](qreal scale, qreal angle) {
    const qreal x = offsetOpt(amount, options) + cx + scale * rx * std::cos(angle);
    const qreal y = offsetOpt(amount, options) + cy + scale * ry * std::sin(angle);
    return QPointF(x, y);
  };
  if (options.roughness == 0.0) {
    const qreal step = increment / 4.0;
    allPoints.push_back({cx + rx * std::cos(-step), cy + ry * std::sin(-step)});
    for (qreal angle = 0.0; angle <= kPi * 2.0; angle += step) {
      const QPointF point(cx + rx * std::cos(angle), cy + ry * std::sin(angle));
      corePoints.push_back(point);
      allPoints.push_back(point);
    }
    allPoints.push_back({cx + rx, cy});
    allPoints.push_back({cx + rx * std::cos(step), cy + ry * std::sin(step)});
    return {allPoints, corePoints};
  }
  const qreal radOffset = offsetOpt(0.5, options) - (kPi / 2.0);
  allPoints.push_back(onEllipse(0.9, radOffset - increment));
  const qreal endAngle = (kPi * 2.0) + radOffset - 0.01;
  for (qreal angle = radOffset; angle < endAngle; angle += increment) {
    const QPointF point = onEllipse(1.0, angle);
    corePoints.push_back(point);
    allPoints.push_back(point);
  }
  allPoints.push_back(onEllipse(1.0, radOffset + (kPi * 2.0) + (overlap * 0.5)));
  allPoints.push_back(onEllipse(0.98, radOffset + overlap));
  allPoints.push_back(onEllipse(0.9, radOffset + (overlap * 0.5)));
  return {allPoints, corePoints};
}

/** ellipseWithParams: the outline, and the points its fill follows. */
QPainterPath ellipseOutline(const QPointF &center, const EllipseParams &params,
                            Options &options,
                            QVector<QPointF> *estimatedPoints) {
  const qreal inner = offset(0.4, 1.0, options);
  const qreal overlap = params.increment * offset(0.1, inner, options);
  auto [first, core] =
      computeEllipsePoints(params.increment, center.x(), center.y(), params.rx,
                           params.ry, 1.0, overlap, options);
  QPainterPath path;
  curveOps(path, first, options);
  if (!options.disableMultiStroke && options.roughness != 0.0) {
    const auto second =
        computeEllipsePoints(params.increment, center.x(), center.y(),
                             params.rx, params.ry, 1.5, 0.0, options)
            .first;
    curveOps(path, second, options);
  }
  if (estimatedPoints != nullptr)
    *estimatedPoints = std::move(core);
  return path;
}

void bezierTo(QPainterPath &path, const QPointF &control1,
              const QPointF &control2, const QPointF &end,
              const QPointF &current, Options &options) {
  const qreal base =
      options.maxRandomnessOffset != 0.0 ? options.maxRandomnessOffset : 1.0;
  const std::array<qreal, 2> ros{base, base + 0.3};
  const int iterations = options.disableMultiStroke ? 1 : 2;
  const bool preserveVertices = options.preserveVertices;
  for (int iteration = 0; iteration < iterations; ++iteration) {
    const qreal amount = ros.at(static_cast<std::size_t>(iteration));
    if (iteration == 0) {
      path.moveTo(current);
    } else {
      const qreal moveX =
          current.x() + (preserveVertices ? 0.0 : offsetOpt(ros.at(0), options));
      const qreal moveY =
          current.y() + (preserveVertices ? 0.0 : offsetOpt(ros.at(0), options));
      path.moveTo(moveX, moveY);
    }
    QPointF finish = end;
    if (!preserveVertices)
      finish = jittered(end, amount, options);
    const QPointF first = jittered(control1, amount, options);
    const QPointF second = jittered(control2, amount, options);
    path.cubicTo(first, second, finish);
  }
}

QPainterPath patternFillPolygons(const QVector<QVector<QPointF>> &polygons,
                                 Options &options) {
  qreal gap = options.hachureGap;
  if (gap < 0.0)
    gap = options.strokeWidth * 4.0;
  gap = jsRound(std::max(gap, 0.1));
  qreal skipOffset = 1.0;
  if (options.roughness >= 1.0 && random(options) > 0.7)
    skipOffset = gap;
  const QVector<QLineF> lines =
      hachureLines(polygons, gap, options.hachureAngle + 90.0,
                   skipOffset != 0.0 ? skipOffset : 1.0);
  QPainterPath path;
  for (const QLineF &segment : lines)
    doubleLine(path, segment.x1(), segment.y1(), segment.x2(), segment.y2(),
               options, true);
  return path;
}

void rotatePoints(QVector<QPointF> &points, qreal degrees) {
  const qreal angle = (kPi / 180.0) * degrees;
  const qreal cosine = std::cos(angle);
  const qreal sine = std::sin(angle);
  for (QPointF &point : points) {
    const qreal x = point.x();
    const qreal y = point.y();
    point = {(x * cosine) - (y * sine), (x * sine) + (y * cosine)};
  }
}

struct EdgeEntry {
  qreal ymin = 0.0;
  qreal ymax = 0.0;
  qreal x = 0.0;
  qreal islope = 0.0;
};

QVector<QLineF> straightHachureLines(const QVector<QVector<QPointF>> &polygons,
                                     qreal gap, qreal stepOffset) {
  QVector<EdgeEntry> edges;
  for (const QVector<QPointF> &polygon : polygons) {
    QVector<QPointF> vertices = polygon;
    if (vertices.isEmpty())
      continue;
    if (vertices.constFirst() != vertices.constLast())
      vertices.push_back(vertices.constFirst());
    if (vertices.size() <= 2)
      continue;
    for (qsizetype index = 0; index + 1 < vertices.size(); ++index) {
      const QPointF &p1 = vertices.at(index);
      const QPointF &p2 = vertices.at(index + 1);
      if (p1.y() != p2.y()) {
        const qreal ymin = std::min(p1.y(), p2.y());
        edges.push_back({ymin, std::max(p1.y(), p2.y()),
                         ymin == p1.y() ? p1.x() : p2.x(),
                         (p2.x() - p1.x()) / (p2.y() - p1.y())});
      }
    }
  }
  std::ranges::stable_sort(edges, [](const EdgeEntry &a, const EdgeEntry &b) {
    if (a.ymin != b.ymin)
      return a.ymin < b.ymin;
    if (a.x != b.x)
      return a.x < b.x;
    return a.ymax < b.ymax;
  });
  QVector<QLineF> lines;
  if (edges.isEmpty())
    return lines;

  QVector<EdgeEntry> active;
  qreal y = edges.constFirst().ymin;
  qsizetype pending = 0;
  qint64 iteration = 0;
  while (!active.isEmpty() || pending < edges.size()) {
    while (pending < edges.size() && edges.at(pending).ymin <= y)
      active.push_back(edges.at(pending++));
    active.removeIf([y](const EdgeEntry &edge) { return edge.ymax <= y; });
    std::ranges::stable_sort(active, [](const EdgeEntry &a, const EdgeEntry &b) {
      return a.x < b.x;
    });
    if (stepOffset != 1.0 ||
        std::fmod(static_cast<qreal>(iteration), gap) == 0.0) {
      for (qsizetype index = 0; index + 1 < active.size(); index += 2)
        lines.push_back(QLineF(jsRound(active.at(index).x), y,
                               jsRound(active.at(index + 1).x), y));
    }
    y += stepOffset;
    for (EdgeEntry &edge : active)
      edge.x += stepOffset * edge.islope;
    ++iteration;
  }
  return lines;
}

} // namespace

QPainterPath line(const QPointF &from, const QPointF &to, Options options) {
  QPainterPath path;
  doubleLine(path, from.x(), from.y(), to.x(), to.y(), options);
  return path;
}

QPainterPath linearPath(const QVector<QPointF> &points, bool close,
                        Options options) {
  QPainterPath path;
  const qsizetype count = points.size();
  if (count > 2) {
    for (qsizetype index = 0; index + 1 < count; ++index)
      doubleLine(path, points.at(index).x(), points.at(index).y(),
                 points.at(index + 1).x(), points.at(index + 1).y(), options);
    if (close)
      doubleLine(path, points.constLast().x(), points.constLast().y(),
                 points.constFirst().x(), points.constFirst().y(), options);
  } else if (count == 2) {
    doubleLine(path, points.at(0).x(), points.at(0).y(), points.at(1).x(),
               points.at(1).y(), options);
  }
  return path;
}

Drawable rectangle(const QRectF &rect, bool hachureFill, Options options) {
  const QVector<QPointF> points{rect.topLeft(), rect.topRight(),
                                rect.bottomRight(), rect.bottomLeft()};
  Drawable drawable;
  // rough.js draws the outline first, then the fill with the same generator.
  for (qsizetype index = 0; index < points.size(); ++index) {
    const QPointF &from = points.at(index);
    const QPointF &to = points.at((index + 1) % points.size());
    doubleLine(drawable.stroke, from.x(), from.y(), to.x(), to.y(), options);
  }
  if (hachureFill)
    drawable.hachure = patternFillPolygons({points}, options);
  return drawable;
}

Drawable ellipse(const QPointF &center, qreal width, qreal height,
                 bool hachureFill, bool solidFill, Options options) {
  Drawable drawable;
  const EllipseParams params = generateEllipseParams(width, height, options);
  QVector<QPointF> estimated;
  drawable.stroke = ellipseOutline(center, params, options, &estimated);
  if (solidFill) {
    drawable.solid = ellipseOutline(center, params, options, nullptr);
    // rough.js's canvas fills an ellipse "nonzero": its two passes overlap.
    drawable.solid.setFillRule(Qt::WindingFill);
  }
  else if (hachureFill)
    drawable.hachure = patternFillPolygons({estimated}, options);
  return drawable;
}

Drawable path(const QPointF &start, const QVector<PathSegment> &segments,
              const QVector<QPointF> &fillPolygon, bool hachureFill,
              Options options) {
  Drawable drawable;
  QPointF current = start;
  for (const PathSegment &segment : segments) {
    if (segment.cubic)
      bezierTo(drawable.stroke, segment.control1, segment.control2,
               segment.end, current, options);
    else
      doubleLine(drawable.stroke, current.x(), current.y(), segment.end.x(),
                 segment.end.y(), options);
    current = segment.end;
  }
  if (hachureFill && fillPolygon.size() > 2)
    drawable.hachure = patternFillPolygons({fillPolygon}, options);
  return drawable;
}

QVector<QLineF> hachureLines(QVector<QVector<QPointF>> polygons, qreal gap,
                             qreal angle, qreal stepOffset) {
  const qreal step = std::max(gap, 0.1);
  if (angle != 0.0) {
    for (QVector<QPointF> &polygon : polygons)
      rotatePoints(polygon, angle);
  }
  QVector<QLineF> lines = straightHachureLines(polygons, step, stepOffset);
  if (angle != 0.0) {
    for (QLineF &segment : lines) {
      QVector<QPointF> ends{segment.p1(), segment.p2()};
      rotatePoints(ends, -angle);
      segment = QLineF(ends.at(0), ends.at(1));
    }
  }
  return lines;
}

} // namespace rough

namespace {

/** Excalidraw's ROUGHNESS.artist. */
constexpr qreal kRoughness = 1.0;

/** rough.js stroke width for a layer of laqta's `size`: half the clean pen.
 *  At the default size 4 that is Excalidraw's "bold" (stroke 2, hachure
 *  weight 1, gap 8), and the double stroke reads about as heavy as a clean
 *  line. A hachure weight of 1 also keeps Qt on its fast thin-line path:
 *  at 1.2 the same 50 layers took 18 ms to paint instead of 5. */
qreal sketchStrokeWidth(const Annotation &annotation) {
  return std::max<qreal>(1.0, annotation.size * 0.5);
}

/** Excalidraw's adjustRoughness(): small shapes wobble less, or the wobble
 *  swamps them. */
qreal adjustedRoughness(qreal width, qreal height, bool rounded, bool linear) {
  const qreal maxSize = std::max(std::abs(width), std::abs(height));
  const qreal minSize = std::min(std::abs(width), std::abs(height));
  if ((minSize >= 20.0 && maxSize >= 50.0) || (minSize >= 15.0 && rounded) ||
      (linear && maxSize >= 50.0))
    return kRoughness;
  return std::min(kRoughness / (maxSize < 10.0 ? 3.0 : 2.0), 2.5);
}

/** Excalidraw's generateRoughOptions() for a solid stroke. */
rough::Options roughOptions(const Annotation &annotation, qreal width,
                            qreal height, bool rounded, bool linear) {
  rough::Options options;
  options.seed = annotation.sketchSeed == 0 ? 1U : annotation.sketchSeed;
  options.strokeWidth = sketchStrokeWidth(annotation);
  options.fillWeight = options.strokeWidth / 2.0;
  options.hachureGap = options.strokeWidth * 4.0;
  options.roughness = adjustedRoughness(width, height, rounded, linear);
  // Excalidraw preserves vertices below ROUGHNESS.cartoonist (2).
  options.preserveVertices = true;
  return options;
}

qreal markerDiameter(const Annotation &annotation) {
  return std::max<qreal>(24.0, annotation.size * 6.0);
}

struct SketchShape {
  rough::Drawable drawable;
  qreal strokeWidth = 0.0;
  qreal fillWeight = 0.0;
};

/** Builds a layer's sketch in its own coordinates, translated into place at
 *  the end, so moving a layer moves its wobble unchanged. */
SketchShape buildSketch(const Annotation &annotation) {
  SketchShape shape;
  shape.strokeWidth = sketchStrokeWidth(annotation);
  shape.fillWeight = shape.strokeWidth / 2.0;
  QPointF origin;
  rough::Drawable &drawable = shape.drawable;
  switch (annotation.kind) {
  case Annotation::Kind::Rectangle: {
    const QRectF bounds = QRectF(annotation.start, annotation.end).normalized();
    origin = bounds.topLeft();
    const qreal width = bounds.width();
    const qreal height = bounds.height();
    const qreal radius =
        std::min({annotation.cornerRadius, width / 2.0, height / 2.0});
    if (radius > 0.0) {
      rough::Options options =
          roughOptions(annotation, width, height, true, false);
      // Excalidraw's rounded rectangle path, its quadratic corners raised to
      // cubics as path-data-parser's normalize() does.
      const auto corner = [](const QPointF &from, const QPointF &control,
                             const QPointF &to) {
        rough::PathSegment segment;
        segment.cubic = true;
        segment.control1 = from + (control - from) * (2.0 / 3.0);
        segment.control2 = to + (control - to) * (2.0 / 3.0);
        segment.end = to;
        return segment;
      };
      const auto straight = [](const QPointF &to) {
        rough::PathSegment segment;
        segment.end = to;
        return segment;
      };
      const QPointF start(radius, 0.0);
      const QVector<rough::PathSegment> segments{
          straight({width - radius, 0.0}),
          corner({width - radius, 0.0}, {width, 0.0}, {width, radius}),
          straight({width, height - radius}),
          corner({width, height - radius}, {width, height},
                 {width - radius, height}),
          straight({radius, height}),
          corner({radius, height}, {0.0, height}, {0.0, height - radius}),
          straight({0.0, radius}),
          corner({0.0, radius}, {0.0, 0.0}, start)};
      QVector<QPointF> polygon;
      if (annotation.filled) {
        QPainterPath outline;
        outline.addRoundedRect(QRectF(0.0, 0.0, width, height), radius,
                               radius);
        polygon = outline.toFillPolygon();
      }
      drawable =
          rough::path(start, segments, polygon, annotation.filled, options);
    } else {
      drawable = rough::rectangle(
          QRectF(0.0, 0.0, width, height), annotation.filled,
          roughOptions(annotation, width, height, false, false));
    }
    break;
  }
  case Annotation::Kind::Ellipse: {
    const QRectF bounds = QRectF(annotation.start, annotation.end).normalized();
    origin = bounds.topLeft();
    rough::Options options =
        roughOptions(annotation, bounds.width(), bounds.height(), false, false);
    options.curveFitting = 1.0;
    drawable = rough::ellipse(
        QPointF(bounds.width() / 2.0, bounds.height() / 2.0), bounds.width(),
        bounds.height(), annotation.filled, false, options);
    break;
  }
  case Annotation::Kind::Line: {
    origin = annotation.start;
    const QPointF end = annotation.end - annotation.start;
    drawable.stroke = rough::linearPath(
        {QPointF(), end}, false,
        roughOptions(annotation, end.x(), end.y(), false, true));
    break;
  }
  case Annotation::Kind::Arrow: {
    origin = annotation.start;
    const SketchArrowFrame frame = sketchArrowFrame(annotation);
    if (frame.heads.isEmpty())
      break;
    const QPointF end = annotation.end - annotation.start;
    QRectF extent = QRectF(QPointF(), end).normalized();
    if (frame.curved)
      extent = extent.united(
          QRectF(frame.control - origin, QSizeF(0.0, 0.0)).normalized());
    const rough::Options options =
        roughOptions(annotation, extent.width(), extent.height(), false, true);
    if (frame.curved) {
      // rough.js's path() for "M start Q control end", the quadratic raised
      // to a cubic as path-data-parser does. curve() through points sampled
      // off the quadratic either kinks near the ends (few points) or wobbles
      // all along (many).
      const QPointF control = frame.control - origin;
      rough::PathSegment shaft;
      shaft.cubic = true;
      shaft.control1 = control * (2.0 / 3.0);
      shaft.control2 = end + (control - end) * (2.0 / 3.0);
      shaft.end = end;
      drawable.stroke = rough::path(QPointF(), {shaft}, {}, false, options).stroke;
    } else {
      drawable.stroke = rough::linearPath({QPointF(), end}, false, options);
    }
    // Excalidraw's "arrow" head: each wing a rough line to the tip, drawn
    // with the arrow's options and at most roughness 1.
    rough::Options head = options;
    head.roughness = std::min<qreal>(1.0, head.roughness);
    for (const SketchArrowFrame::Head &arrowHead : frame.heads) {
      drawable.stroke.addPath(rough::line(arrowHead.leftWing - origin,
                                          arrowHead.tip - origin, head));
      drawable.stroke.addPath(rough::line(arrowHead.rightWing - origin,
                                          arrowHead.tip - origin, head));
    }
    break;
  }
  case Annotation::Kind::Marker: {
    const qreal diameter = markerDiameter(annotation);
    origin = annotation.start - QPointF(diameter / 2.0, diameter / 2.0);
    drawable = rough::ellipse(
        QPointF(diameter / 2.0, diameter / 2.0), diameter, diameter, false,
        true, roughOptions(annotation, diameter, diameter, false, false));
    break;
  }
  default:
    break;
  }
  drawable.stroke.translate(origin);
  drawable.hachure.translate(origin);
  drawable.solid.translate(origin);
  return shape;
}

QFont markerFont(const Annotation &annotation) {
  QFont font = annotationTextFont(annotation.size, TextFont::Excalifont);
  font.setPixelSize(
      static_cast<int>(std::max<qreal>(13.0, annotation.size * 3.8)));
  return font;
}

} // namespace

bool sketchDrawsKind(Annotation::Kind kind) {
  switch (kind) {
  case Annotation::Kind::Rectangle:
  case Annotation::Kind::Ellipse:
  case Annotation::Kind::Line:
  case Annotation::Kind::Arrow:
  case Annotation::Kind::Marker:
    return true;
  default:
    return false;
  }
}

bool sketchStyleApplies(Annotation::Kind kind) {
  return sketchDrawsKind(kind) || kind == Annotation::Kind::Text;
}

bool paintsSketch(const Annotation &annotation) {
  return annotation.drawStyle == DrawStyle::Sketch &&
         sketchDrawsKind(annotation.kind);
}

TextFont defaultTextFont(DrawStyle style) {
  return style == DrawStyle::Sketch ? TextFont::Excalifont
                                    : TextFont::InterDisplay;
}

QString drawStyleName(DrawStyle style) {
  return style == DrawStyle::Sketch ? QStringLiteral("sketch")
                                    : QStringLiteral("clean");
}

void paintSketchAnnotation(QPainter &painter, const Annotation &annotation) {
  const SketchShape shape = buildSketch(annotation);
  const rough::Drawable &drawable = shape.drawable;
  painter.save();
  if (!drawable.solid.isEmpty()) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(annotation.color);
    painter.drawPath(drawable.solid);
  }
  painter.setBrush(Qt::NoBrush);
  if (!drawable.hachure.isEmpty()) {
    painter.setPen(QPen(annotation.color, shape.fillWeight, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(drawable.hachure);
  }
  if (!drawable.stroke.isEmpty()) {
    painter.setPen(QPen(annotation.color, shape.strokeWidth, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(drawable.stroke);
  }
  if (annotation.kind == Annotation::Kind::Marker) {
    const qreal diameter = markerDiameter(annotation);
    const QRectF marker(annotation.start.x() - diameter / 2.0,
                        annotation.start.y() - diameter / 2.0, diameter,
                        diameter);
    painter.setFont(markerFont(annotation));
    painter.setPen(Qt::white);
    painter.drawText(marker, Qt::AlignCenter,
                     QString::number(annotation.number));
  }
  painter.restore();
}

QRectF sketchPaintedBounds(const Annotation &annotation) {
  const SketchShape shape = buildSketch(annotation);
  const rough::Drawable &drawable = shape.drawable;
  // A Bezier stays inside its control points, so their box plus half the pen
  // and a pixel of antialiasing holds every painted pixel.
  QRectF bounds;
  const auto add = [&bounds](const QPainterPath &path, qreal pen) {
    if (path.isEmpty())
      return;
    const qreal extent = pen / 2.0 + 1.0;
    const QRectF reach =
        path.controlPointRect().adjusted(-extent, -extent, extent, extent);
    bounds = bounds.isNull() ? reach : bounds.united(reach);
  };
  add(drawable.stroke, shape.strokeWidth);
  add(drawable.hachure, shape.fillWeight);
  add(drawable.solid, 0.0);
  if (annotation.kind == Annotation::Kind::Marker) {
    // The number is centred on the marker; wide numbers can spill past it.
    const qreal diameter = markerDiameter(annotation);
    const QFontMetricsF metrics(markerFont(annotation));
    const qreal half =
        std::max(diameter,
                 metrics.horizontalAdvance(QString::number(annotation.number)) +
                     metrics.height()) /
        2.0;
    const QRectF number(annotation.start - QPointF(half, half),
                        annotation.start + QPointF(half, half));
    bounds = bounds.isNull() ? number : bounds.united(number);
  }
  return bounds;
}
