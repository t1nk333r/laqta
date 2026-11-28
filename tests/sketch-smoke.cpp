/** @fileoverview Tests the sketch look (plan 002): the rough.js port, sketch
 *  bounds, clean renders unchanged since before the plan, the operation log,
 *  Excalifont, the K key and the [editor] style key. */
#include "sketch-smoke.hpp"

#include "capture.hpp"
#include "editor.hpp"
#include "output-config.hpp"
#include "sketch.hpp"

#include <QApplication>
#include <QByteArray>
#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontInfo>
#include <QImage>
#include <QPainter>
#include <QRawFont>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QVector>
#include <QtTest/QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

// --- Clean fixture -------------------------------------------------------
// Shared verbatim with the probe that recorded kCleanDigests from a build of
// 71985de, the tree before plan 002. It uses only Annotation fields that
// exist on both sides.
struct CleanCase {
  const char *name;
  Annotation annotation;
  bool fontFree; // true when no font is involved in its pixels
};

QVector<CleanCase> cleanFixture() {
  QVector<CleanCase> cases;
  const auto base = [](Annotation::Kind kind, QPointF start, QPointF end,
                       QColor color, qreal size) {
    Annotation annotation;
    annotation.kind = kind;
    annotation.start = start;
    annotation.end = end;
    annotation.color = color;
    annotation.size = size;
    return annotation;
  };
  const QColor red(QStringLiteral("#ff375f"));
  const QColor blue(QStringLiteral("#0a84ff"));
  const QColor yellow(QStringLiteral("#ffd60a"));
  const std::array<ArrowStyle, 4> arrowStyles{ArrowStyle::Standard, ArrowStyle::Pointy,
                                    ArrowStyle::Curved, ArrowStyle::Double};
  const std::array<const char *, 4> arrowNames{"arrow-standard", "arrow-pointy",
                                    "arrow-curved", "arrow-double"};
  for (std::size_t index = 0; index < arrowStyles.size(); ++index) {
    Annotation arrow = base(Annotation::Kind::Arrow, {40, 200}, {260, 60}, red,
                            4.0 + static_cast<qreal>(index) * 2.0);
    arrow.arrowStyle = arrowStyles.at(index);
    cases.push_back({arrowNames.at(index), arrow, true});
  }
  Annotation bent = base(Annotation::Kind::Arrow, {30, 40}, {280, 190}, blue, 3.0);
  bent.arrowStyle = ArrowStyle::Double;
  bent.curveControl = QPointF(250, 20);
  cases.push_back({"arrow-double-control", bent, true});
  cases.push_back({"line", base(Annotation::Kind::Line, {20, 30}, {300, 210}, blue, 5.0), true});
  Annotation freehand = base(Annotation::Kind::Freehand, {}, {}, yellow, 6.0);
  for (int step = 0; step <= 24; ++step)
    freehand.points.push_back(QPointF(20 + step * 11.5, 120 + 50 * std::sin(step * 0.45)));
  freehand.rawPoints = freehand.points;
  freehand.smoothingLevel = 0;
  freehand.start = freehand.points.first();
  freehand.end = freehand.points.last();
  cases.push_back({"freehand", freehand, true});
  Annotation highlighter = freehand;
  highlighter.kind = Annotation::Kind::Highlighter;
  highlighter.rawPoints.clear();
  highlighter.color = QColor(255, 214, 10, 255);
  highlighter.size = 5.0;
  cases.push_back({"highlighter", highlighter, true});
  cases.push_back({"rectangle", base(Annotation::Kind::Rectangle, {30, 40}, {250, 190}, red, 4.0), true});
  Annotation rounded = base(Annotation::Kind::Rectangle, {60, 30}, {290, 200}, blue, 6.0);
  rounded.cornerRadius = 18.0;
  cases.push_back({"rectangle-rounded", rounded, true});
  Annotation filledRect = base(Annotation::Kind::Rectangle, {250, 190}, {40, 50}, yellow, 4.0);
  filledRect.filled = true;
  cases.push_back({"rectangle-filled", filledRect, true});
  cases.push_back({"ellipse", base(Annotation::Kind::Ellipse, {20, 20}, {300, 220}, red, 3.0), true});
  Annotation filledEllipse = base(Annotation::Kind::Ellipse, {80, 60}, {240, 180}, blue, 4.0);
  filledEllipse.filled = true;
  cases.push_back({"ellipse-filled", filledEllipse, true});
  Annotation solid = base(Annotation::Kind::Redaction, {40, 40}, {160, 120}, red, 4.0);
  solid.redactionStyle = RedactionStyle::Solid;
  cases.push_back({"redaction-solid", solid, true});
  Annotation pixelate = base(Annotation::Kind::Redaction, {120, 80}, {300, 220}, red, 4.0);
  pixelate.redactionStyle = RedactionStyle::Pixelate;
  pixelate.redactionSeed = 12345U;
  cases.push_back({"redaction-pixelate", pixelate, true});
  Annotation spotlight = base(Annotation::Kind::Spotlight, {60, 50}, {220, 170}, yellow, 4.0);
  spotlight.spotlightShape = SpotlightShape::Ellipse;
  spotlight.magnification = 2.0;
  cases.push_back({"spotlight-ellipse", spotlight, true});
  Annotation spotRect = spotlight;
  spotRect.spotlightShape = SpotlightShape::RoundedRectangle;
  spotRect.magnification = 1.5;
  cases.push_back({"spotlight-rounded", spotRect, true});
  Annotation marker = base(Annotation::Kind::Marker, {160, 120}, {160, 120}, red, 5.0);
  marker.number = 7;
  cases.push_back({"marker", marker, false});
  Annotation mono = base(Annotation::Kind::Text, {30, 80}, {30, 80}, blue, 4.0);
  mono.text = QStringLiteral("Mono 0123");
  mono.textFont = TextFont::JetBrainsMono;
  mono.textBackground = TextBackground::Pill;
  cases.push_back({"text-mono-pill", mono, false});
  Annotation inter = base(Annotation::Kind::Text, {30, 150}, {30, 150}, red, 5.0);
  inter.text = QStringLiteral("Inter outline\nsecond line");
  inter.textFont = TextFont::InterDisplay;
  inter.textBackground = TextBackground::Outline;
  cases.push_back({"text-inter-outline", inter, false});
  Annotation wrapped = base(Annotation::Kind::Text, {20, 60}, {20, 60}, yellow, 4.0);
  wrapped.text = QStringLiteral("A plain label that wraps at its width");
  wrapped.textFont = TextFont::InterDisplay;
  wrapped.textBackground = TextBackground::Plain;
  wrapped.textWidth = 160.0;
  cases.push_back({"text-inter-wrapped", wrapped, false});
  return cases;
}

CaptureData cleanFixtureCapture() {
  CaptureData capture;
  capture.monitor.name = QStringLiteral("TEST");
  capture.monitor.geometry = {0, 0, 320, 240};
  capture.monitor.pixelSize = {320, 240};
  capture.monitor.scale = 1.0;
  capture.source = QImage(320, 240, QImage::Format_ARGB32_Premultiplied);
  for (int y = 0; y < 240; ++y)
    for (int x = 0; x < 320; ++x)
      capture.source.setPixel(x, y, qRgb((x * 7 + y * 3) % 256, (x ^ y) % 256,
                                         (x * y / 64) % 256));
  capture.previewSize = capture.source.size();
  return capture;
}

QByteArray imageDigest(const QImage &image) {
  const QImage pixels = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
  QCryptographicHash hash(QCryptographicHash::Sha256);
  const QByteArray size = QByteArray::number(pixels.width()) + 'x' +
                          QByteArray::number(pixels.height());
  hash.addData(size);
  for (int y = 0; y < pixels.height(); ++y)
    hash.addData(QByteArrayView(reinterpret_cast<const char *>(pixels.constScanLine(y)),
                                pixels.width() * 4));
  return hash.result().toHex().left(16);
}
// --- End of the shared fixture -------------------------------------------

/** What 71985de rendered for each fixture case: a plain render, a render on
 *  the Slate backdrop, an editor-scale (0.5) paint, and the painted bounds.
 *  Recorded once with a build of that tree. Cases with fonts depend on the
 *  installed FreeType and fonts (the marker uses the system's Noto Sans), so
 *  only their geometry is asserted here; plan 002's Evidence records that
 *  they matched too on the machine the change was made on. */
struct CleanDigest {
  const char *name;
  const char *plain;
  const char *framed;
  const char *preview;
  const char *bounds;
};
constexpr std::array<CleanDigest, 21> kCleanDigests{{
    {"arrow-standard", "4d00e7625f6bd726", "8c99d97f78384959", "bc2801049af410eb", "37.500000,57.500000,225.000000,145.000000"},
    {"arrow-pointy", "5c0026762f7e5a1a", "c63488b4848fdc7a", "a8665fcb30ac909a", "38.496679,59.000000,222.503321,142.790933"},
    {"arrow-curved", "397322a8b8b2079b", "65e56e8b9e21614e", "a647c49e8471abb6", "34.750000,41.665203,230.500000,163.584797"},
    {"arrow-double", "fc8dbbfd736ff47f", "d96502bb536f7c11", "463e1e97655c0003", "27.868511,38.458129,238.381489,167.791871"},
    {"arrow-double-control", "c31abb0a726ce99a", "37a79c42d6ee2ee5", "d9229dace28f0237", "27.500000,30.586008,260.161161,161.913992"},
    {"line", "d6f3b065d275bbff", "d4dfdea501dcfa83", "d5d5e6a1d967169a", "16.500000,26.500000,287.000000,187.000000"},
    {"freehand", "1f0e1902af49cbf6", "47a722f94e511359", "b89e10f2f6c87531", "16.000000,66.953188,284.000000,106.010201"},
    {"highlighter", "dfa73eec99844a26", "c70d5f1e7182eb6f", "ebb52100441b6a24", "11.500000,62.453188,293.000000,115.010201"},
    {"rectangle", "4767b2a2676ed93c", "b7c5fc41443c2063", "5afe394509c15820", "27.000000,37.000000,226.000000,156.000000"},
    {"rectangle-rounded", "cb7715f1bdc1802d", "c8bc04dd0cf94daa", "7ea6817f6e3e99c1", "56.000000,26.000000,238.000000,178.000000"},
    {"rectangle-filled", "7ec2bf7a889e2f9a", "2dc683a1c9febeb7", "631ed2402b95dbf3", "39.000000,49.000000,212.000000,142.000000"},
    {"ellipse", "5c0e696067497112", "e6939501a58f7bf0", "c8a2e91586f2635a", "17.500000,17.500000,285.000000,205.000000"},
    {"ellipse-filled", "5055861cd77113f9", "f268c5d73324db37", "c392e11d24f750c6", "79.000000,59.000000,162.000000,122.000000"},
    {"redaction-solid", "0c00d009f9708aae", "46de6c1873eba9d8", "012587dd302e8eb6", "0.000000,0.000000,0.000000,0.000000"},
    {"redaction-pixelate", "15e360557c9176e7", "a30aac6ff162f69e", "012587dd302e8eb6", "0.000000,0.000000,0.000000,0.000000"},
    {"spotlight-ellipse", "389a917c7c5449a2", "bb863a5a5397e906", "012587dd302e8eb6", "58.000000,48.000000,164.000000,124.000000"},
    {"spotlight-rounded", "5f8b13334ded9fa4", "69e8cb18e92f1a00", "012587dd302e8eb6", "58.000000,48.000000,164.000000,124.000000"},
    {"marker", "9e9d8740ac90b714", "0395b996ce88d2e4", "0f69b2660cc3fdad", "143.125000,103.125000,33.750000,33.750000"},
    {"text-mono-pill", "c7ec3f715720aa4e", "7b8656fcd4de66fb", "596b7a748596355e", "24.249688,53.859063,119.360000,35.140937"},
    {"text-inter-outline", "4f609e8462499891", "c186ab9b0c1d41f9", "52b2aa32ec9522c6", "29.000000,124.781250,136.484375,62.468750"},
    {"text-inter-wrapped", "031560853e5282c0", "946898ae7006aa47", "bc7843b5f9b04590", "19.000000,39.625000,161.359375,50.375000"},
}};
/** Every font-free case in one document, on Aurora, Overflow. */
constexpr const char *kCleanFontFreeCombined = "30590e403b4c4ce5";
/** The whole fixture's operation log, saved: its digest and byte count. */
constexpr const char *kCleanLogDigest = "c2630d2329b61bac";
constexpr qint64 kCleanLogBytes = 5239;

QByteArray boundsText(const QRectF &bounds) {
  std::array<char, 160> text{};
  std::snprintf(text.data(), text.size(), "%.6f,%.6f,%.6f,%.6f", bounds.x(),
                bounds.y(), bounds.width(), bounds.height());
  return {text.data()};
}

OperationLog fixtureLog(const QVector<Annotation> &annotations,
                        const QSize &previewSize) {
  OperationLog log;
  log.previewSize = previewSize;
  quint64 id = 1;
  for (Annotation annotation : annotations) {
    annotation.id = id++;
    Operation op;
    op.type = Operation::Type::Annotate;
    op.annotations = {annotation};
    log.ops.push_back(op);
  }
  log.index = static_cast<int>(log.ops.size());
  log.nextId = id;
  return log;
}

QByteArray savedLogBytes(const OperationLog &log, QString &error) {
  QTemporaryDir directory;
  const QString path = QDir(directory.path()).filePath(QStringLiteral("log.json"));
  if (!directory.isValid() || !saveOperationLog(path, log, error))
    return {};
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return {};
  return file.readAll();
}

/** Clean layers render byte-for-byte as 71985de rendered them. With
 *  LAQTA_PRINT_CLEAN_DIGESTS set, prints every case, font cases included, in
 *  the recording probe's format for a direct diff. */
bool checkCleanUnchanged(QString &error) {
  const CaptureData capture = cleanFixtureCapture();
  const QRectF selection(QPointF(), QSizeF(capture.previewSize));
  const QVector<CleanCase> cases = cleanFixture();
  const bool print = qEnvironmentVariableIsSet("LAQTA_PRINT_CLEAN_DIGESTS");
  if (cases.size() != static_cast<qsizetype>(kCleanDigests.size())) {
    error = QStringLiteral("Clean fixture and its digests disagree in size");
    return false;
  }
  QVector<Annotation> all;
  QVector<Annotation> fontFree;
  for (qsizetype index = 0; index < cases.size(); ++index) {
    const CleanCase &item = cases.at(index);
    const CleanDigest &expected = kCleanDigests.at(static_cast<std::size_t>(index));
    const QByteArray plain = imageDigest(
        renderCapture(capture, selection, {item.annotation}, BackgroundStyle::None));
    const QByteArray framed = imageDigest(
        renderCapture(capture, selection, {item.annotation}, BackgroundStyle::Slate,
                      true, CanvasBoundaryMode::Framed));
    QImage previewImage(320, 240, QImage::Format_ARGB32_Premultiplied);
    previewImage.fill(Qt::transparent);
    {
      QPainter painter(&previewImage);
      painter.setRenderHint(QPainter::Antialiasing, true);
      paintAnnotation(painter, item.annotation, 0.5);
    }
    const QByteArray preview = imageDigest(previewImage);
    const QByteArray bounds = boundsText(annotationPaintedBounds(item.annotation));
    if (print)
      std::printf("%s %d %s %s %s %s\n", item.name, item.fontFree ? 1 : 0,
                  plain.constData(), framed.constData(), preview.constData(),
                  bounds.constData());
    all.push_back(item.annotation);
    if (item.fontFree)
      fontFree.push_back(item.annotation);
    if (std::strcmp(item.name, expected.name) != 0) {
      error = QStringLiteral("Clean fixture order changed at %1").arg(index);
      return false;
    }
    if (item.fontFree &&
        (plain != expected.plain || framed != expected.framed ||
         preview != expected.preview)) {
      error = QStringLiteral("Clean %1 no longer renders as before plan 002")
                  .arg(QString::fromLatin1(item.name));
      return false;
    }
    if (item.annotation.kind != Annotation::Kind::Text &&
        bounds != expected.bounds) {
      error = QStringLiteral("Clean %1 painted bounds changed: %2")
                  .arg(QString::fromLatin1(item.name), QString::fromLatin1(bounds));
      return false;
    }
  }
  const QByteArray combined = imageDigest(renderCapture(
      capture, selection, fontFree, BackgroundStyle::Aurora, true,
      CanvasBoundaryMode::Overflow));
  const QByteArray json = savedLogBytes(fixtureLog(all, capture.previewSize), error);
  const QByteArray jsonDigest =
      QCryptographicHash::hash(json, QCryptographicHash::Sha256).toHex().left(16);
  if (print) {
    std::printf("combined-fontfree %s\n", combined.constData());
    std::printf("json %s %lld\n", jsonDigest.constData(),
                static_cast<long long>(json.size()));
  }
  if (combined != kCleanFontFreeCombined) {
    error = QStringLiteral("A clean document no longer renders as before plan 002");
    return false;
  }
  if (jsonDigest != kCleanLogDigest || json.size() != kCleanLogBytes) {
    error = QStringLiteral("A clean document's operation log changed");
    return false;
  }
  return true;
}

Annotation sketched(Annotation annotation, quint32 seed) {
  annotation.drawStyle = DrawStyle::Sketch;
  annotation.sketchSeed = seed;
  return annotation;
}

/** Every kind the sketch look outlines, several shapes of each. */
QVector<Annotation> sketchKinds() {
  QVector<Annotation> kinds;
  for (const CleanCase &item : cleanFixture()) {
    if (sketchDrawsKind(item.annotation.kind))
      kinds.push_back(item.annotation);
  }
  Annotation tiny;
  tiny.kind = Annotation::Kind::Rectangle;
  tiny.start = {10, 10};
  tiny.end = {18, 16};
  tiny.color = Qt::black;
  tiny.size = 4.0;
  kinds.push_back(tiny);
  Annotation longLine = tiny;
  longLine.kind = Annotation::Kind::Line;
  longLine.start = {-40, 300};
  longLine.end = {700, -60};
  kinds.push_back(longLine);
  Annotation roundedFilled = tiny;
  roundedFilled.start = {300, 20};
  roundedFilled.end = {20, 260};
  roundedFilled.cornerRadius = 30.0;
  roundedFilled.filled = true;
  kinds.push_back(roundedFilled);
  Annotation shortArrow = tiny;
  shortArrow.kind = Annotation::Kind::Arrow;
  shortArrow.start = {50, 50};
  shortArrow.end = {62, 47};
  kinds.push_back(shortArrow);
  Annotation bigMarker = tiny;
  bigMarker.kind = Annotation::Kind::Marker;
  bigMarker.start = {200, 200};
  bigMarker.size = 12.0;
  bigMarker.number = 128;
  kinds.push_back(bigMarker);
  return kinds;
}

QImage paintedAlone(const Annotation &annotation, const QPoint &offset,
                    const QSize &size) {
  QImage image(size, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  QPainter painter(&image);
  painter.setRenderHint(QPainter::Antialiasing, true);
  painter.translate(offset);
  paintAnnotation(painter, annotation);
  painter.end();
  return image;
}

/** The same seed draws the same sketch every time; another seed does not;
 *  moving a layer keeps its wobble; and every painted pixel falls inside
 *  annotationPaintedBounds() so canvas growth and damage never clip it. */
bool checkSketchGeometry(QString &error) {
  // rough.js's generator: Math.imul(48271, seed) & (2^31 - 1), over 2^31.
  rough::Random generator(1);
  const qreal first = generator.next();
  const qreal second = generator.next();
  if (first != 48271.0 / 2147483648.0 || second != 182605793.0 / 2147483648.0) {
    error = QStringLiteral("The sketch generator is not rough.js's Park-Miller");
    return false;
  }
  rough::Options options;
  options.seed = 42;
  const QPainterPath once = rough::line({0, 0}, {300, 40}, options);
  const QPainterPath again = rough::line({0, 0}, {300, 40}, options);
  options.seed = 43;
  const QPainterPath other = rough::line({0, 0}, {300, 40}, options);
  if (once != again || once == other ||
      once.elementCount() != 8) {
    error = QStringLiteral("A rough line is not a pure function of its seed");
    return false;
  }
  // hachure-fill: a 40 x 40 square at angle 0 and gap 10 has four scan lines,
  // at y = 0, 10, 20 and 30 (an edge ends where y reaches its ymax).
  const QVector<QLineF> scan = rough::hachureLines(
      {{QPointF(0, 0), QPointF(40, 0), QPointF(40, 40), QPointF(0, 40)}}, 10, 0);
  if (scan.size() != 4 || scan.constFirst() != QLineF(0, 0, 40, 0)) {
    error = QStringLiteral("Hachure scan lines are wrong (%1)").arg(scan.size());
    return false;
  }

  const QSize canvas(1000, 700);
  const QPoint offset(160, 220);
  const std::array<qreal, 4> sizes{2.0, 4.0, 7.0, 12.0};
  for (const Annotation &kind : sketchKinds()) {
    for (quint32 seed = 1; seed <= 10; ++seed) {
      for (const qreal size : sizes) {
        Annotation layer = sketched(kind, seed * 2654435761U);
        layer.size = size;
        const QRectF bounds = annotationPaintedBounds(layer);
        const QImage image = paintedAlone(layer, offset, canvas);
        int left = canvas.width();
        int top = canvas.height();
        int right = -1;
        int bottom = -1;
        for (int y = 0; y < image.height(); ++y) {
          const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
          for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
              continue;
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
          }
        }
        if (right < 0) {
          error = QStringLiteral("Sketch %1 painted nothing")
                      .arg(static_cast<int>(layer.kind));
          return false;
        }
        const QRectF ink(left - offset.x(), top - offset.y(), right - left + 1,
                         bottom - top + 1);
        // Canvas growth and repaint damage both round bounds out to whole
        // pixels, so whole pixels are what must hold the ink.
        if (!QRectF(bounds.toAlignedRect()).contains(ink)) {
          error = QStringLiteral("Sketch kind %1 (seed %2, size %3) painted "
                                 "outside its bounds: ink %4,%5 %6x%7, "
                                 "bounds %8,%9 %10x%11")
                      .arg(static_cast<int>(layer.kind))
                      .arg(layer.sketchSeed)
                      .arg(size)
                      .arg(ink.x())
                      .arg(ink.y())
                      .arg(ink.width())
                      .arg(ink.height())
                      .arg(bounds.x())
                      .arg(bounds.y())
                      .arg(bounds.width())
                      .arg(bounds.height());
          return false;
        }
        if (seed == 1 && size == 4.0) {
          if (paintedAlone(layer, offset, canvas) != image) {
            error = QStringLiteral("A sketch layer painted differently twice");
            return false;
          }
          Annotation reseeded = layer;
          reseeded.sketchSeed += 1;
          if (paintedAlone(reseeded, offset, canvas) == image) {
            error = QStringLiteral("Another seed drew the same sketch");
            return false;
          }
          Annotation moved = layer;
          const QPointF delta(37, 11);
          moved.start += delta;
          moved.end += delta;
          if (moved.curveControl)
            *moved.curveControl += delta;
          const QRectF shifted = annotationPaintedBounds(moved).translated(-delta);
          if (std::abs(shifted.left() - bounds.left()) > 1e-6 ||
              std::abs(shifted.top() - bounds.top()) > 1e-6 ||
              std::abs(shifted.width() - bounds.width()) > 1e-6 ||
              std::abs(shifted.height() - bounds.height()) > 1e-6) {
            error = QStringLiteral("Moving a sketch layer changed its wobble");
            return false;
          }
          Annotation clean = layer;
          clean.drawStyle = DrawStyle::Clean;
          if (paintedAlone(clean, offset, canvas) == image) {
            error = QStringLiteral("A sketch layer painted like a clean one");
            return false;
          }
        }
      }
    }
  }
  // An export rebuilt from the same layers is the same image.
  const CaptureData capture = cleanFixtureCapture();
  QVector<Annotation> layers;
  quint32 seed = 7;
  for (const Annotation &kind : sketchKinds())
    layers.push_back(sketched(kind, seed++));
  const QRectF selection(QPointF(), QSizeF(capture.previewSize));
  if (renderCapture(capture, selection, layers, BackgroundStyle::Aurora, true,
                    CanvasBoundaryMode::Overflow) !=
      renderCapture(capture, selection, layers, BackgroundStyle::Aurora, true,
                    CanvasBoundaryMode::Overflow)) {
    error = QStringLiteral("A sketch document exported differently twice");
    return false;
  }
  return true;
}

bool checkOperationLog(QString &error) {
  QTemporaryDir directory;
  if (!directory.isValid()) {
    error = QStringLiteral("Could not create a sketch log directory");
    return false;
  }
  Annotation box;
  box.kind = Annotation::Kind::Rectangle;
  box.start = {10, 20};
  box.end = {200, 120};
  box.color = QColor(QStringLiteral("#e03131"));
  box.size = 4.0;
  box.filled = true;
  Annotation ring = box;
  ring.kind = Annotation::Kind::Ellipse;
  ring.filled = false;
  const OperationLog log =
      fixtureLog({sketched(box, 0xdeadbeefU), ring}, QSize(320, 240));
  const QString path = QDir(directory.path()).filePath(QStringLiteral("sketch.json"));
  OperationLog loaded;
  if (!saveOperationLog(path, log, error) ||
      !loadOperationLog(path, loaded, error) || loaded != log) {
    error = QStringLiteral("A sketch layer did not survive the operation log: %1")
                .arg(error);
    return false;
  }
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error = QStringLiteral("Could not read the sketch log back");
    return false;
  }
  const QByteArray json = file.readAll();
  if (json.count("\"style\":\"sketch\"") != 1 ||
      json.count("\"sketchSeed\":\"3735928559\"") != 1) {
    error = QStringLiteral("Only the sketch layer should record its style");
    return false;
  }

  // A log from before plan 002 has neither key, and its labels may name
  // Neucha, which Excalifont replaced.
  const QString old = QDir(directory.path()).filePath(QStringLiteral("old.json"));
  QFile oldFile(old);
  if (!oldFile.open(QIODevice::WriteOnly) ||
      oldFile.write(R"({"version": 1, "index": 2, "nextId": 3, "nextMarker": 1,
 "ops": [
  {"type": "annotate", "annotation": {"id": "1", "tool": "rectangle",
   "start": [1, 2], "end": [30, 40], "color": "#ffff0000", "size": 4}},
  {"type": "annotate", "annotation": {"id": "2", "tool": "text",
   "start": [5, 60], "end": [5, 60], "color": "#ff000000", "size": 4,
   "text": "Hi", "textWidth": 0, "textFont": "neucha"}}]})") < 0) {
    error = QStringLiteral("Could not write an old operation log");
    return false;
  }
  oldFile.close();
  OperationLog legacy;
  if (!loadOperationLog(old, legacy, error)) {
    error = QStringLiteral("An old operation log no longer loads: %1").arg(error);
    return false;
  }
  if (legacy.ops.size() != 2 ||
      legacy.ops.at(0).annotations.constFirst().drawStyle != DrawStyle::Clean ||
      legacy.ops.at(0).annotations.constFirst().sketchSeed != 0 ||
      legacy.ops.at(1).annotations.constFirst().textFont != TextFont::Excalifont) {
    error = QStringLiteral("An old log did not reopen clean, with Neucha as "
                           "Excalifont");
    return false;
  }
  return true;
}

bool checkExcalifont(QString &error) {
  const QFont font = annotationTextFont(5.0, TextFont::Excalifont);
  const QRawFont raw = QRawFont::fromFont(font);
  if (QFontInfo(font).family() != QStringLiteral("Excalifont") ||
      annotationTextFontName(TextFont::Excalifont) != QStringLiteral("Excalifont") ||
      !raw.isValid() || !raw.supportsCharacter(QChar(u'A')) ||
      !raw.supportsCharacter(QChar(u'é')) ||
      !raw.supportsCharacter(QChar(u'Ж')) ||
      !raw.supportsCharacter(QChar(u'Σ'))) {
    error = QStringLiteral("Bundled Excalifont did not load (got %1)")
                .arg(QFontInfo(font).family());
    return false;
  }
  return true;
}

bool checkConfig(QApplication &application, QString &error) {
  QTemporaryDir directory;
  if (!directory.isValid()) {
    error = QStringLiteral("Could not create a config directory");
    return false;
  }
  const auto write = [&](const QByteArray &contents) {
    const QString path = QDir(directory.path()).filePath(QStringLiteral("laqta/laqta.conf"));
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
  };
  const QString path = QDir(directory.path()).filePath(QStringLiteral("laqta/laqta.conf"));
  if (loadEditorSketchStyle(path)) {
    error = QStringLiteral("A missing config started in the sketch style");
    return false;
  }
  if (!write("[editor]\nstyle = clean\n") || loadEditorSketchStyle(path) ||
      !write("[editor]\nstyle = Sketch \n") || !loadEditorSketchStyle(path)) {
    error = QStringLiteral("[editor] style was not read");
    return false;
  }
  const QByteArray oldConfigHome = qgetenv("XDG_CONFIG_HOME");
  const auto restore = qScopeGuard([&] {
    oldConfigHome.isNull() ? qunsetenv("XDG_CONFIG_HOME")
                           : qputenv("XDG_CONFIG_HOME", oldConfigHome);
  });
  qputenv("XDG_CONFIG_HOME", directory.path().toUtf8());
  CaptureData capture = cleanFixtureCapture();
  CaptureEditor editor(capture, CaptureEditor::CaptureMode::File);
  editor.setSuppressSnapshots(true);
  application.processEvents();
  if (editor.drawStyleForTest() != DrawStyle::Sketch ||
      editor.nextTextFontForTest() != TextFont::Excalifont) {
    error = QStringLiteral("[editor] style = sketch did not set the start style");
    return false;
  }
  return true;
}

bool checkEditorToggle(QApplication &application, QString &error) {
  CaptureData capture;
  capture.monitor.name = QStringLiteral("TEST");
  capture.monitor.geometry = {0, 0, 400, 300};
  capture.monitor.pixelSize = {400, 300};
  capture.monitor.scale = 1.0;
  capture.source = QImage(400, 300, QImage::Format_ARGB32_Premultiplied);
  capture.source.fill(QColor(QStringLiteral("#f8f9fa")));
  capture.previewSize = capture.source.size();
  CaptureEditor editor(capture, CaptureEditor::CaptureMode::File);
  editor.setSuppressSnapshots(true);
  editor.resize(800, 600);
  editor.show();
  application.processEvents();
  const QPointF origin = editor.editImageRectForTest().topLeft();
  const auto at = [&](qreal x, qreal y) {
    return (origin + QPointF(x, y)).toPoint();
  };
  const auto drag = [&](QPoint from, QPoint to) {
    QTest::mousePress(&editor, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(&editor, (from + to) / 2, 5);
    QTest::mouseMove(&editor, to, 5);
    QTest::mouseRelease(&editor, Qt::LeftButton, Qt::NoModifier, to);
    application.processEvents();
  };
  const auto last = [&]() -> const Annotation & {
    return editor.currentAnnotationsForTest().constLast();
  };
  if (editor.drawStyleForTest() != DrawStyle::Clean ||
      editor.nextTextFontForTest() != TextFont::InterDisplay) {
    error = QStringLiteral("The editor did not start clean, in Inter Display");
    return false;
  }

  // With nothing selected, K sets the style of the next layers.
  QTest::keyClick(&editor, Qt::Key_K);
  if (editor.drawStyleForTest() != DrawStyle::Sketch ||
      editor.nextTextFontForTest() != TextFont::Excalifont ||
      !editor.statusForTest().contains(QStringLiteral("sketch"))) {
    error = QStringLiteral("K did not switch the next layers to sketch");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_R);
  drag(at(40, 40), at(200, 150));
  if (editor.annotationCountForTest() != 1 ||
      last().kind != Annotation::Kind::Rectangle ||
      last().drawStyle != DrawStyle::Sketch || last().sketchSeed == 0) {
    error = QStringLiteral("A rectangle drawn in sketch style was not sketched");
    return false;
  }
  const quint32 firstSeed = last().sketchSeed;
  drag(at(60, 200), at(150, 280));
  if (editor.annotationCountForTest() != 2 || last().sketchSeed == firstSeed) {
    error = QStringLiteral("Two sketch layers shared one wobble");
    return false;
  }

  QTest::keyClick(&editor, Qt::Key_K);
  QTest::keyClick(&editor, Qt::Key_E);
  drag(at(220, 60), at(360, 200));
  if (editor.annotationCountForTest() != 3 ||
      last().kind != Annotation::Kind::Ellipse ||
      last().drawStyle != DrawStyle::Clean || last().sketchSeed != 0) {
    error = QStringLiteral("K did not switch the next layers back to clean");
    return false;
  }

  // With a layer selected, K restyles it as one undoable operation.
  QTest::keyClick(&editor, Qt::Key_V);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, at(220, 130));
  application.processEvents();
  if (editor.selectedCountForTest() != 1) {
    error = QStringLiteral("The clean ellipse could not be selected");
    return false;
  }
  const int before = editor.operationIndex();
  QTest::keyClick(&editor, Qt::Key_K);
  application.processEvents();
  if (editor.operationIndex() != before + 1 ||
      last().drawStyle != DrawStyle::Sketch || last().sketchSeed == 0 ||
      editor.drawStyleForTest() != DrawStyle::Clean ||
      !editor.statusForTest().contains(QStringLiteral("sketch"))) {
    error = QStringLiteral("K did not sketch the selected layer alone");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_Z, Qt::ControlModifier);
  application.processEvents();
  if (editor.operationIndex() != before || last().drawStyle != DrawStyle::Clean) {
    error = QStringLiteral("Undo did not restore the layer's clean style");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_Y, Qt::ControlModifier);
  application.processEvents();
  if (editor.operationIndex() != before + 1 ||
      last().drawStyle != DrawStyle::Sketch) {
    error = QStringLiteral("Redo did not reapply the sketch style");
    return false;
  }

  // Alt+D gives the copy its own wobble.
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, at(220, 130));
  application.processEvents();
  const quint32 originalSeed = last().sketchSeed;
  QTest::keyClick(&editor, Qt::Key_D, Qt::AltModifier);
  application.processEvents();
  if (editor.annotationCountForTest() != 4 ||
      last().drawStyle != DrawStyle::Sketch || last().sketchSeed == 0 ||
      last().sketchSeed == originalSeed) {
    error = QStringLiteral("A duplicated sketch layer kept the original's seed");
    return false;
  }

  // A label in the sketch style is Excalifont; K moves it to Inter Display.
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, at(390, 290));
  application.processEvents();
  if (editor.selectedCountForTest() != 0) {
    error = QStringLiteral("Clicking away did not clear the selection");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_K);
  QTest::keyClick(&editor, Qt::Key_T);
  const QPoint labelPoint = at(300, 245);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, labelPoint);
  application.processEvents();
  QTest::keyClicks(QApplication::focusWidget(), QStringLiteral("Hand"));
  QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return,
                  Qt::ControlModifier);
  application.processEvents();
  if (last().kind != Annotation::Kind::Text ||
      last().textFont != TextFont::Excalifont ||
      last().drawStyle != DrawStyle::Sketch) {
    error = QStringLiteral("A sketch label did not default to Excalifont");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_V);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier,
                    labelPoint + QPoint(12, 8));
  application.processEvents();
  if (editor.selectedCountForTest() != 1) {
    error = QStringLiteral("The sketch label could not be selected");
    return false;
  }
  QTest::keyClick(&editor, Qt::Key_K);
  application.processEvents();
  if (last().drawStyle != DrawStyle::Clean ||
      last().textFont != TextFont::InterDisplay) {
    error = QStringLiteral("K did not move a sketch label to Inter Display");
    return false;
  }

  // K with nothing selected keeps a face chosen with Shift+T for the next
  // label (sketch's Excalifont cycles on to JetBrains Mono).
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, at(390, 290));
  application.processEvents();
  QTest::keyClick(&editor, Qt::Key_T);
  QTest::keyClick(&editor, Qt::Key_T, Qt::ShiftModifier);
  QTest::keyClick(&editor, Qt::Key_K);
  const QPoint monoPoint = at(385, 110);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, monoPoint);
  application.processEvents();
  QTest::keyClicks(QApplication::focusWidget(), QStringLiteral("Mono"));
  QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return,
                  Qt::ControlModifier);
  application.processEvents();
  if (last().kind != Annotation::Kind::Text ||
      last().drawStyle != DrawStyle::Clean ||
      last().textFont != TextFont::JetBrainsMono) {
    error = QStringLiteral("K discarded the face chosen with Shift+T");
    return false;
  }
  editor.close();
  return true;
}

/** Times 50 layers painted onto a full HD frame, clean and sketch, as an
 *  export or a full repaint would. */
bool checkSpeed(QString &error) {
  QVector<Annotation> clean;
  const std::array<Annotation::Kind, 5> kinds{
      Annotation::Kind::Rectangle, Annotation::Kind::Ellipse,
      Annotation::Kind::Line, Annotation::Kind::Arrow, Annotation::Kind::Marker};
  for (int index = 0; index < 50; ++index) {
    Annotation layer;
    layer.kind = kinds.at(static_cast<std::size_t>(index) % kinds.size());
    const qreal x = 40.0 + (index % 10) * 180.0;
    const int row = index / 10;
    const qreal y = 40.0 + row * 200.0;
    layer.start = {x, y};
    layer.end = {x + 150.0, y + 160.0};
    layer.color = QColor(QStringLiteral("#e03131"));
    layer.size = 4.0;
    layer.number = index + 1;
    layer.filled = index % 3 == 0;
    layer.arrowStyle = static_cast<ArrowStyle>(index % 4);
    clean.push_back(layer);
  }
  QVector<Annotation> sketch;
  for (const Annotation &layer : clean)
    sketch.push_back(sketched(layer, static_cast<quint32>(sketch.size()) + 11U));
  const auto paintMs = [](const QVector<Annotation> &layers) {
    QImage frame(1920, 1080, QImage::Format_ARGB32_Premultiplied);
    qint64 best = -1;
    for (int run = 0; run < 5; ++run) {
      frame.fill(Qt::white);
      QElapsedTimer timer;
      timer.start();
      QPainter painter(&frame);
      painter.setRenderHint(QPainter::Antialiasing, true);
      for (const Annotation &layer : layers)
        paintAnnotation(painter, layer);
      painter.end();
      const qint64 elapsed = timer.nsecsElapsed();
      best = best < 0 ? elapsed : std::min(best, elapsed);
    }
    return static_cast<double>(best) / 1e6;
  };
  const auto boundsMs = [](const QVector<Annotation> &layers) {
    QElapsedTimer timer;
    timer.start();
    for (int run = 0; run < 10; ++run)
      static_cast<void>(captureCanvasRect(QSizeF(1920, 1080), layers,
                                          CanvasBoundaryMode::Overflow));
    return static_cast<double>(timer.nsecsElapsed()) / 1e7;
  };
  const double cleanPaint = paintMs(clean);
  const double sketchPaint = paintMs(sketch);
  const double cleanBounds = boundsMs(clean);
  const double sketchBounds = boundsMs(sketch);
  std::printf("sketch speed: 50 layers on 1920x1080, best of 5: clean %.2f ms, "
              "sketch %.2f ms; canvas bounds: clean %.3f ms, sketch %.3f ms\n",
              cleanPaint, sketchPaint, cleanBounds, sketchBounds);
  // Generous: this guards against a pathological regression, not a budget.
  if (sketchPaint > 400.0 || sketchBounds > 40.0) {
    error = QStringLiteral("Sketch painting is too slow: %1 ms").arg(sketchPaint);
    return false;
  }
  return true;
}

/** Clean and sketch side by side, for looking at. */
bool writeSampleSheets(const QString &outputRoot, QString &error) {
  struct Row {
    const char *label;
    Annotation layer;
  };
  const QColor ink(QStringLiteral("#1e1e1e"));
  const QColor red(QStringLiteral("#e03131"));
  const QColor blue(QStringLiteral("#1971c2"));
  const auto layer = [](Annotation::Kind kind, QPointF start, QPointF end,
                        QColor color) {
    Annotation annotation;
    annotation.kind = kind;
    annotation.start = start;
    annotation.end = end;
    annotation.color = color;
    annotation.size = 4.0;
    return annotation;
  };
  QVector<Row> rows;
  rows.push_back({"rectangle", layer(Annotation::Kind::Rectangle, {30, 20}, {250, 110}, ink)});
  Annotation rounded = layer(Annotation::Kind::Rectangle, {30, 20}, {250, 110}, blue);
  rounded.cornerRadius = 16.0;
  rows.push_back({"rounded rectangle", rounded});
  Annotation filled = layer(Annotation::Kind::Rectangle, {30, 20}, {250, 110}, red);
  filled.filled = true;
  rows.push_back({"filled rectangle", filled});
  rows.push_back({"ellipse", layer(Annotation::Kind::Ellipse, {30, 15}, {250, 115}, ink)});
  Annotation filledEllipse = layer(Annotation::Kind::Ellipse, {30, 15}, {250, 115}, blue);
  filledEllipse.filled = true;
  rows.push_back({"filled ellipse", filledEllipse});
  rows.push_back({"line", layer(Annotation::Kind::Line, {30, 100}, {250, 30}, ink)});
  const std::array<std::pair<const char *, ArrowStyle>, 4> arrows{{
      {"arrow standard", ArrowStyle::Standard},
      {"arrow pointy", ArrowStyle::Pointy},
      {"arrow curved", ArrowStyle::Curved},
      {"arrow double", ArrowStyle::Double}}};
  for (const auto &[name, style] : arrows) {
    Annotation arrow = layer(Annotation::Kind::Arrow, {30, 95}, {250, 35}, red);
    arrow.arrowStyle = style;
    rows.push_back({name, arrow});
  }
  Annotation marker = layer(Annotation::Kind::Marker, {140, 65}, {140, 65}, red);
  marker.number = 3;
  rows.push_back({"marker", marker});
  Annotation text = layer(Annotation::Kind::Text, {40, 75}, {40, 75}, ink);
  text.text = QStringLiteral("Click here!");
  text.size = 6.0;
  rows.push_back({"text", text});

  constexpr int cellWidth = 300;
  constexpr int cellHeight = 130;
  constexpr int labelWidth = 150;
  for (const int scale : {1, 2}) {
    QImage sheet((labelWidth + 2 * cellWidth) * scale,
                 static_cast<int>(rows.size()) * cellHeight * scale,
                 QImage::Format_ARGB32_Premultiplied);
    sheet.fill(Qt::white);
    QPainter painter(&sheet);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.scale(scale, scale);
    quint32 seed = 1;
    for (qsizetype index = 0; index < rows.size(); ++index) {
      const int top = static_cast<int>(index) * cellHeight;
      painter.setPen(QColor(QStringLiteral("#868e96")));
      painter.setFont(annotationTextFont(2.8, TextFont::InterDisplay));
      painter.drawText(QRectF(10, top, labelWidth - 10, cellHeight),
                       Qt::AlignVCenter | Qt::AlignLeft,
                       QString::fromLatin1(rows.at(index).label));
      painter.drawLine(QPointF(0, top), QPointF(labelWidth + 2 * cellWidth, top));
      for (int column = 0; column < 2; ++column) {
        Annotation drawn = rows.at(index).layer;
        if (column == 1) {
          drawn = sketched(drawn, seed++);
          if (drawn.kind == Annotation::Kind::Text)
            drawn.textFont = defaultTextFont(DrawStyle::Sketch);
        }
        painter.save();
        painter.translate(labelWidth + column * cellWidth, top);
        paintAnnotation(painter, drawn);
        painter.restore();
      }
    }
    painter.end();
    const QString path = outputRoot + QStringLiteral("-sketch-sheet@%1x.png").arg(scale);
    if (!sheet.save(path, "PNG")) {
      error = QStringLiteral("Could not write %1").arg(path);
      return false;
    }
  }
  return true;
}

} // namespace

bool runSketchSmoke(QApplication &application, const QString &outputRoot,
                    QString &error) {
  return checkExcalifont(error) && checkCleanUnchanged(error) &&
         checkSketchGeometry(error) && checkOperationLog(error) &&
         checkConfig(application, error) &&
         checkEditorToggle(application, error) && checkSpeed(error) &&
         writeSampleSheets(outputRoot, error);
}
