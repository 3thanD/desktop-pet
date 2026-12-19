// Pure logic for the UI Automation adapter: turn a TextPattern snapshot (visible text,
// per-line bounding rectangles, first-cell rectangle; physical screen px) into a cell
// grid. Unit-tested on Linux with recorded/fabricated snapshots.
#pragma once
#include "winfo.h"
#include <QList>
#include <QStringList>

namespace petterm {

struct UiaInput {
    QString text;              // GetText(-1) of the visible range
    QList<PhysRect> lines;     // GetBoundingRectangles of the visible range
    bool haveCell = false;
    PhysRect cell;             // first character of the visible range
    PhysRect element;          // bounding rect of the TextPattern element (may be empty)
};

struct UiaGrid {
    bool ok = false;
    QString error;
    int cols = 0, rows = 0;
    double cw = 0, ch = 0;     // physical px
    double ox = 0, oy = 0;     // physical screen px of the grid's top-left
    QStringList cells;         // exactly `rows` rows
};

UiaGrid uiaToGrid(const UiaInput &in);

} // namespace petterm
