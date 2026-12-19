// WezTerm adapter: reads panes through `wezterm cli` (the GUI's own mux socket,
// read-only commands only: list, list-clients, get-text).
#pragma once
#include "terminal.h"
#include <QHash>
#include <QProcessEnvironment>

namespace petterm {

class WezTermAdapter : public TerminalAdapter {
public:
    QString name() const override { return QStringLiteral("wezterm"); }
    bool matches(const Window &w) const override;
    int priority(const Window &w) const override;
    std::variant<GridInfo, QString> gridInfo(const Window &w, double scale) const override;
    std::optional<QStringList> readCells(const Window &w, const GridInfo &info) const override;

    static QString locateCli(qint64 pid);          // "" when not found
    static QString runtimeDir();                   // where gui-sock-<pid> lives

private:
    struct Handle { QString exe; QProcessEnvironment env; int paneId = -1; };
    mutable QHash<QString, Handle> handles_;       // by Window::id
};

} // namespace petterm
