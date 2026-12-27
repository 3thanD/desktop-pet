// Faithful port of scripts/helper.py (scan, geom, monitor, cursor). Keep the two in sync:
// fake/tests/test_helper_parity.py runs both on the same fixtures and diffs the JSON.
#include "helper_core.h"
#include "compositor_ext.h"
#include "terminals/terminal.h"

#include <QJsonArray>
#include <QRandomGenerator>
#include <algorithm>

namespace core {

bool rectsIntersect(const Window &a, const Window &b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

bool isCovered(const Window &target, const QList<Window> &peers, bool overlayOpen)
{
    if (overlayOpen)
        return true;
    for (const Window &c : peers) {
        if (c.id == target.id || !rectsIntersect(target, c))
            continue;
        if (c.fullscreen)
            return true;
        if (c.floating && !target.floating)
            return true;
        if (c.floating && target.floating && c.focusRank < target.focusRank)
            return true;
    }
    return false;
}

WorkspaceView workspaceView(const Compositor &comp)
{
    WorkspaceView v;
    std::optional<Monitor> mon = comp.focusedMonitor();
    std::optional<QList<Window>> wins = comp.listWindows();
    if (!mon || !wins)
        return v;
    v.mon = mon;
    for (const Window &w : *wins)
        if (w.workspace == mon->workspace)
            v.peers.append(w);
    return v;
}

Rng Rng::global()
{
    Rng r;
    r.randint = [](int lo, int hi) { return int(QRandomGenerator::global()->bounded(qint64(lo), qint64(hi) + 1)); };
    r.random = [] { return QRandomGenerator::global()->generateDouble(); };
    return r;
}

static bool isAsciiAlnum(uint c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

QList<Run> findRuns(const QStringList &lines, int cols, int rows, Rng &rng, int limit)
{
    QList<Run> runs;
    const int nrows = int(std::min<qsizetype>(lines.size(), std::max(rows, 0)));
    for (int r = 0; r < nrows; ++r) {
        QList<uint> line = lines[r].toUcs4();
        if (cols >= 0 && line.size() > cols)
            line.resize(cols);
        int i = 0;
        const int len = int(line.size());
        while (i < len) {
            if (!isAsciiAlnum(line[i])) { ++i; continue; }
            const int s = i;
            while (i < len && isAsciiAlnum(line[i]))
                ++i;
            const int e = i;
            if (e - s < 2)
                continue;
            const int n = rng.randint(2, std::min(5, e - s));
            const int st = rng.randint(s, e - n);
            QString text;
            for (int k = st; k < st + n; ++k)
                text.append(QChar(char16_t(line[k])));   // ASCII only
            runs.append({r, st, text});
        }
    }
    // random.shuffle (Fisher-Yates)
    for (qsizetype k = runs.size() - 1; k > 0; --k)
        std::swap(runs[k], runs[rng.randint(0, int(k))]);
    if (runs.size() > limit)
        runs.resize(limit);
    return runs;
}

QJsonObject unsupportedCompositor()
{
#ifdef Q_OS_WIN
    const QString msg = QStringLiteral("desktop-pet could not read the Windows desktop (window list unavailable)");
#elif defined(Q_OS_MACOS)
    const QString msg = QStringLiteral("desktop-pet found no display on this Mac");
#else
    const QString msg = QStringLiteral("pet-helper has no window-system adapter for this platform (set PET_FAKE_COMPOSITOR for tests)");
#endif
    return {{"ok", false}, {"reason", "unsupported-compositor"}, {"message", msg}};
}

static TerminalAdapter *adapterFor(const TerminalSet &terms, const Window &w)
{
    for (TerminalAdapter *a : terms.adapters)
        if (a && a->matches(w))
            return a;
    return nullptr;
}

QJsonObject scan(const Compositor &comp, const TerminalSet &terms, const QString &prefer, Rng &rng)
{
    const WorkspaceView view = workspaceView(comp);
    if (!view.mon)
        return {{"ok", false}, {"reason", "no-compositor-data"}};
    const Monitor &mon = *view.mon;

    struct Cand { int score; double tie; Window w; TerminalAdapter *term; };
    QList<Cand> cands;
    QStringList otherTerms;
    int noRc = 0;
    for (const Window &w : view.peers) {
        TerminalAdapter *term = adapterFor(terms, w);
        if (!term) {
            if (terms.knownUnsupported.contains(w.app.toLower()))
                otherTerms.append(w.app);
            continue;
        }
        if (isCovered(w, view.peers, mon.overlayOpen))
            continue;
        const int score = (!prefer.isEmpty() && w.id == prefer) ? -1 : term->priority(w);
        cands.append({score, rng.random(), w, term});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand &a, const Cand &b) {
        return a.score != b.score ? a.score < b.score : a.tie < b.tie;
    });
    for (const Cand &c : cands) {
        const std::variant<GridInfo, QString> res = c.term->gridInfo(c.w, mon.scale);
        if (const QString *err = std::get_if<QString>(&res)) {
            if (*err == QLatin1String("no-remote-control"))
                ++noRc;
            continue;
        }
        const GridInfo &info = std::get<GridInfo>(res);
        const std::optional<QStringList> lines = c.term->readCells(c.w, info);
        if (!lines) {
            ++noRc;
            continue;
        }
        const QList<Run> runs = findRuns(*lines, info.cols, info.rows, rng);
        if (runs.isEmpty())
            continue;
        QJsonArray jruns;
        for (const Run &r : runs)
            jruns.append(QJsonObject{{"row", r.row}, {"col", r.col}, {"text", r.text}});
        return {
            {"ok", true}, {"address", c.w.id}, {"class", c.w.app}, {"pid", c.w.pid},
            {"terminal", c.term->name()}, {"monitor", mon.name}, {"scale", mon.scale},
            {"x", c.w.x - mon.x}, {"y", c.w.y - mon.y}, {"w", c.w.w}, {"h", c.w.h},
            {"cols", info.cols}, {"rows", info.rows}, {"cw", info.cw}, {"ch", info.ch},
            {"ox", info.ox}, {"oy", info.oy}, {"font", info.font}, {"fontPx", info.fontPx},
            {"runs", jruns},
        };
    }
    QString reason;
    if (noRc)
        reason = QStringLiteral("no-remote-control");
    else if (!otherTerms.isEmpty() && cands.isEmpty())
        reason = QStringLiteral("unsupported-terminal");
    else
        reason = QStringLiteral("no-terminal");
    return {{"ok", false}, {"reason", reason}, {"monitor", mon.name},
            {"terminals", QJsonArray::fromStringList(otherTerms.mid(0, 3))}};
}

QJsonObject geom(const Compositor &comp, const QString &addr)
{
    const std::optional<QList<Window>> wins = comp.listWindows();
    if (!wins)
        return {{"ok", false}};
    auto it = std::find_if(wins->begin(), wins->end(), [&](const Window &w) { return w.id == addr; });
    if (it == wins->end())
        return {{"ok", true}, {"exists", false}, {"visible", false}};
    const Window w = *it;
    const WorkspaceView view = workspaceView(comp);
    const bool onWs = view.mon && std::any_of(view.peers.begin(), view.peers.end(),
                                              [&](const Window &p) { return p.id == addr; });
    const bool covered = onWs && isCovered(w, view.peers, view.mon->overlayOpen);
    const int mx = view.mon ? view.mon->x : 0, my = view.mon ? view.mon->y : 0;
    return {{"ok", true}, {"exists", true}, {"visible", onWs && !covered},
            {"monitor", view.mon ? view.mon->name : QString()},
            {"x", w.x - mx}, {"y", w.y - my}, {"w", w.w}, {"h", w.h}};
}

QJsonObject cursor(const Compositor &comp)
{
    const std::optional<QPoint> pos = comp.cursorPos();
    const std::optional<Monitor> mon = comp.focusedMonitor();
    if (!pos || !mon)
        return {{"ok", false}};
    return {{"ok", true}, {"x", pos->x() - mon->x}, {"y", pos->y() - mon->y}, {"monitor", mon->name}};
}

bool frontmostFullscreen(const Compositor &comp)
{
    const WorkspaceView view = workspaceView(comp);
    const Window *front = nullptr;
    for (const Window &w : view.peers)
        if (!front || w.focusRank < front->focusRank)
            front = &w;
    return front && front->fullscreen;
}

QJsonObject monitor(const Compositor &comp)
{
    const std::optional<Monitor> m = comp.focusedMonitor();
    bool fullscreen = false;
    if (m) {
        std::optional<bool> fs;
        if (auto *ext = dynamic_cast<const CompositorExt *>(&comp))
            fs = ext->foregroundFullscreen();
        fullscreen = fs ? *fs : frontmostFullscreen(comp);
    }
    return {{"ok", bool(m)}, {"monitor", m ? m->name : QString()}, {"fullscreen", fullscreen}};
}

}  // namespace core
