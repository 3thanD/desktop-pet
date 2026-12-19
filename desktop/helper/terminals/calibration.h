// Manual calibration fallback. If the pet's bite marks land beside the letters, a
// tester can nudge them per terminal in %USERPROFILE%\.config\desktop-pet\terminals.json
// (or $PET_TERMINALS_JSON):
//   { "wezterm": { "dx": 0, "dy": -3, "cw": 0, "ch": 0, "fontPx": 0 },
//     "windowsterminal": { "dx": 1, "dy": 0 } }
// dx/dy are added to the grid origin (logical px); cw/ch/fontPx, when > 0, replace the
// computed cell size / font size.
#pragma once
#include "terminal.h"

namespace petterm {

struct Calibration { double dx = 0, dy = 0, cw = 0, ch = 0, fontPx = 0; };

QString calibrationPath();
Calibration calibrationFor(const QString &terminal);   // zeros when absent
void applyCalibration(GridInfo &g, const Calibration &c);

} // namespace petterm
