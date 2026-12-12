/** @fileoverview Declares the sketch-style smoke test (plan 002). */
#pragma once

#include <QString>

class QApplication;

/** Checks the sketch look: rough.js port determinism, painted bounds, clean
 *  renders unchanged from before plan 002, the operation log, Excalifont, the
 *  K key and the [editor] style key. Writes clean-versus-sketch sample sheets
 *  beside `outputRoot`. */
[[nodiscard]] bool runSketchSmoke(QApplication &application,
                                  const QString &outputRoot, QString &error);
