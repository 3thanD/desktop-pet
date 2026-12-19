// Windows Terminal / conhost adapter via UI Automation TextPattern (read-only: it only
// reads text and bounding rectangles; it never sends input or focuses anything).
// Only active on Windows; set PET_DISABLE_UIA=1 to turn it off (the pet then treats
// these terminals as unsupported and eats berries).
#pragma once
#include "terminal.h"
#include <QHash>

namespace petterm {

bool uiaDisabled();

class UiaTerminalAdapter : public TerminalAdapter {
public:
    QString name() const override { return QStringLiteral("windowsterminal"); }
    bool matches(const Window &w) const override;
    int priority(const Window &w) const override;
    std::variant<GridInfo, QString> gridInfo(const Window &w, double scale) const override;
    std::optional<QStringList> readCells(const Window &w, const GridInfo &info) const override;

private:
    mutable QHash<QString, QStringList> cells_;   // last snapshot by Window::id
};

} // namespace petterm
