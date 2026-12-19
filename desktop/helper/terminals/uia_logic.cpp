#include "uia_logic.h"
#include "textgrid.h"
#include <algorithm>
#include <cmath>

namespace petterm {

namespace {
double median(QList<double> v)
{
    if (v.isEmpty()) return 0;
    std::sort(v.begin(), v.end());
    return v.at(v.size() / 2);
}
QStringList splitLines(const QString &text)
{
    QString t = text;
    t.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    t.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QStringList l = t.split(QLatin1Char('\n'));
    if (!l.isEmpty() && l.last().isEmpty())
        l.removeLast();   // text ends with a line break
    return l;
}
} // namespace

UiaGrid uiaToGrid(const UiaInput &in)
{
    UiaGrid g;
    const QStringList raw = splitLines(in.text);
    int maxLen = 0;
    for (const QString &l : raw)
        maxLen = std::max(maxLen, int(normalizeRow(l, 0).size()));

    QList<double> heights;
    for (const PhysRect &r : in.lines)
        if (r.h() > 0) heights << r.h();

    // Cell height / width and origin.
    if (in.haveCell && in.cell.w() > 0 && in.cell.h() > 0) {
        g.ch = in.cell.h();
        g.cw = in.cell.w();
        if (!raw.isEmpty() && !raw.first().isEmpty() && isWideBmp(raw.first().at(0).unicode()))
            g.cw /= 2;   // first cell holds a double-width glyph
        g.ox = in.cell.l;
        g.oy = in.cell.t;
    } else if (!heights.isEmpty()) {
        g.ch = median(heights);
        QList<double> widths;
        for (int i = 0; i < in.lines.size() && i < raw.size(); ++i) {
            const int n = normalizeRow(raw.at(i), 0).size();
            if (n > 0 && in.lines.at(i).w() > 0) widths << in.lines.at(i).w() / n;
        }
        g.cw = median(widths);
        double left = 1e18;
        for (const PhysRect &r : in.lines) left = std::min(left, r.l);
        g.ox = left;
        g.oy = in.lines.first().t;
    }
    if (!(g.ch >= 4 && g.ch <= 400 && g.cw >= 2 && g.cw <= 200)) {
        g.error = QStringLiteral("no-cell-geometry");
        return g;
    }

    // Rows: lines in the visible range (one rect per line), capped by the element.
    int rows = std::max(int(raw.size()), int(in.lines.size()));
    int elemRows = 0, elemCols = 0;
    if (in.element.w() > 0 && in.element.h() > 0) {
        elemRows = int(std::floor((in.element.b - g.oy) / g.ch + 0.05));
        elemCols = int(std::floor((in.element.r - g.ox) / g.cw + 0.05));
    }
    if (elemRows > 0)
        rows = rows > 0 ? std::min(rows, elemRows) : elemRows;

    // Columns: widest line rectangle, at least the longest text line.
    int rectCols = 0;
    for (const PhysRect &r : in.lines)
        rectCols = std::max(rectCols, int(std::lround((r.r - g.ox) / g.cw)));
    // With an exact cell rect the line rectangles span whole rows (Windows Terminal);
    // without one they may stop at the last glyph (old conhost), so trust the element.
    int cols = (in.haveCell && rectCols > 0) ? rectCols : (elemCols > 0 ? elemCols : rectCols);
    cols = std::max(cols, maxLen);
    if (elemCols > 0)
        cols = std::min(cols, std::max(elemCols, maxLen));
    if (rows <= 0 || cols <= 0) {
        g.error = QStringLiteral("empty");
        return g;
    }
    g.rows = rows;
    g.cols = cols;
    g.cells = toRows(raw.join(QLatin1Char('\n')), rows, cols);
    g.ok = true;
    return g;
}

} // namespace petterm
