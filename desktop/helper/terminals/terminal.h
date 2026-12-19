// Terminal adapter interface (frozen; see docs/WINDOWS-PORT.md).
// Mirrors scripts/terminals/__init__.py.
#pragma once
#include "../adapter.h"
#include <QStringList>
#include <variant>

struct GridInfo {
    int cols = 0, rows = 0;
    double cw = 0, ch = 0;   // cell size, logical px
    double ox = 0, oy = 0;   // grid origin inside the window, logical px
    QString font;            // font family for redrawing burned letters
    int fontPx = 12;
};

class TerminalAdapter {
public:
    virtual ~TerminalAdapter() = default;
    virtual QString name() const = 0;
    virtual bool matches(const Window &w) const = 0;
    virtual int priority(const Window &w) const = 0;   // lower = preferred
    // GridInfo, or a reason string such as "no-remote-control".
    virtual std::variant<GridInfo, QString> gridInfo(const Window &w, double scale) const = 0;
    // Visible screen text, one string per row (exactly info.rows rows), or nullopt.
    virtual std::optional<QStringList> readCells(const Window &w, const GridInfo &info) const = 0;
};

QList<TerminalAdapter *> terminalAdapters();       // ordered
QStringList knownUnsupportedTerminals();           // lower-case app names, e.g. "windowsterminal"
