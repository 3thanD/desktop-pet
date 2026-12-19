// Optional diagnostics for pet-helper (e.g. a `pet-helper term-debug` command):
// runs the matching adapter on one window and returns a JSON object with the grid,
// the error reason, the calibration file path and the first rows it read.
// Helps testers fill in terminals.json when bite marks land beside the letters.
#pragma once
#include "terminal.h"
#include <QJsonObject>

namespace petterm {
QJsonObject describeTerminal(const Window &w, double scale);
}
