// pet-helper core logic: a faithful C++ port of scripts/helper.py's
// scan / geom / monitor / cursor commands, independent of the platform adapter.
#pragma once
#include "adapter.h"
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include <utility>

class TerminalAdapter;

namespace core {

bool rectsIntersect(const Window &a, const Window &b);
// helper.py is_covered(): another window (or a scratchpad) is drawn over the target.
bool isCovered(const Window &target, const QList<Window> &peers, bool overlayOpen);

struct WorkspaceView {
    std::optional<Monitor> mon;
    QList<Window> peers;   // windows on the focused monitor's visible workspace
};
// helper.py workspace_view().
WorkspaceView workspaceView(const Compositor &comp);

struct Run { int row, col; QString text; };
// Random source: returns a uniform integer in [lo, hi] (inclusive), and a double in [0, 1).
struct Rng {
    std::function<int(int, int)> randint;
    std::function<double()> random;
    static Rng global();
};
// helper.py find_runs(): random 2..5-character slices of alphanumeric runs (>= 2 chars),
// shuffled, at most `limit`. Columns count Unicode code points like Python strings.
QList<Run> findRuns(const QStringList &lines, int cols, int rows, Rng &rng, int limit = 40);

// The terminal side of scan(); lets tests swap in a fake terminal set.
struct TerminalSet {
    QList<TerminalAdapter *> adapters;
    QStringList knownUnsupported;   // lower-case app names
};

QJsonObject unsupportedCompositor();
QJsonObject scan(const Compositor &comp, const TerminalSet &terms, const QString &prefer, Rng &rng);
QJsonObject geom(const Compositor &comp, const QString &addr);
QJsonObject cursor(const Compositor &comp);
// helper.py cmd_monitor() plus "fullscreen" (foreground window fullscreen on the focused monitor).
QJsonObject monitor(const Compositor &comp);

// Generic fallback for "fullscreen" when the adapter has no CompositorExt:
// the frontmost window (lowest focusRank) on the focused workspace is fullscreen.
bool frontmostFullscreen(const Compositor &comp);

}  // namespace core
