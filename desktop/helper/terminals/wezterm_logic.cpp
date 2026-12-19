#include "wezterm_logic.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace petterm {

// ---------------------------------------------------------------- JSON

QList<WezPane> parseWezList(const QByteArray &json, bool *ok)
{
    QList<WezPane> out;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (ok) *ok = (err.error == QJsonParseError::NoError && doc.isArray());
    if (!doc.isArray())
        return out;
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        if (o.isEmpty())
            continue;
        WezPane p;
        p.windowId = o.value(QStringLiteral("window_id")).toInt(-1);
        p.tabId = o.value(QStringLiteral("tab_id")).toInt(-1);
        p.paneId = o.value(QStringLiteral("pane_id")).toInt(-1);
        p.workspace = o.value(QStringLiteral("workspace")).toString();
        const QJsonObject size = o.value(QStringLiteral("size")).toObject();
        p.rows = size.value(QStringLiteral("rows")).toInt();
        p.cols = size.value(QStringLiteral("cols")).toInt();
        p.pixelWidth = size.value(QStringLiteral("pixel_width")).toInt();
        p.pixelHeight = size.value(QStringLiteral("pixel_height")).toInt();
        p.dpi = size.value(QStringLiteral("dpi")).toInt();
        p.title = o.value(QStringLiteral("title")).toString();
        p.tabTitle = o.value(QStringLiteral("tab_title")).toString();
        p.windowTitle = o.value(QStringLiteral("window_title")).toString();
        p.leftCol = o.value(QStringLiteral("left_col")).toInt();
        p.topRow = o.value(QStringLiteral("top_row")).toInt();
        p.isActive = o.value(QStringLiteral("is_active")).toBool();
        p.isZoomed = o.value(QStringLiteral("is_zoomed")).toBool();
        if (p.paneId >= 0 && p.rows > 0 && p.cols > 0)
            out << p;
    }
    return out;
}

std::optional<int> parseFocusedPane(const QByteArray &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    std::optional<int> best;
    double bestIdle = 1e18;
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        const QJsonValue f = o.value(QStringLiteral("focused_pane_id"));
        if (!f.isDouble())
            continue;
        const QJsonObject idle = o.value(QStringLiteral("idle_time")).toObject();
        const double t = idle.value(QStringLiteral("secs")).toDouble(1e17)
            + idle.value(QStringLiteral("nanos")).toDouble(0) / 1e9;
        if (t < bestIdle) {
            bestIdle = t;
            best = f.toInt();
        }
    }
    return best;
}

// ---------------------------------------------------------------- selection

WezSelection selectWezPane(const QList<WezPane> &panes, const QString &windowTitle,
                           const std::function<std::optional<int>()> &focusedPane)
{
    WezSelection sel;
    if (panes.isEmpty()) {
        sel.error = QStringLiteral("no-remote-control");
        return sel;
    }
    // Windows, in list order.
    QList<int> windows;
    for (const WezPane &p : panes)
        if (!windows.contains(p.windowId))
            windows << p.windowId;

    auto titleOf = [&](int win) {
        for (const WezPane &p : panes)
            if (p.windowId == win)
                return p.windowTitle;
        return QString();
    };
    int win = -1;
    const QString wt = windowTitle.trimmed();
    for (int w : windows)
        if (!wt.isEmpty() && titleOf(w).trimmed() == wt) { win = w; break; }
    if (win < 0 && windows.size() == 1)
        win = windows.first();
    if (win < 0 && !wt.isEmpty()) {
        for (int w : windows) {
            const QString t = titleOf(w).trimmed();
            if (!t.isEmpty() && (wt.contains(t) || t.contains(wt))) { win = w; break; }
        }
    }
    if (win < 0) {
        sel.error = QStringLiteral("unsupported-layout");
        return sel;
    }

    QList<int> tabs;
    for (const WezPane &p : panes)
        if (p.windowId == win && !tabs.contains(p.tabId))
            tabs << p.tabId;
    sel.tabCount = tabs.size();

    auto activeOf = [&](int tab) -> WezPane {
        WezPane first;
        bool haveFirst = false;
        for (const WezPane &p : panes) {
            if (p.windowId != win || p.tabId != tab)
                continue;
            if (p.isZoomed)
                return p;
            if (!haveFirst) { first = p; haveFirst = true; }
        }
        for (const WezPane &p : panes)
            if (p.windowId == win && p.tabId == tab && p.isActive)
                return p;
        return first;
    };

    int tab = -1;
    // 1) Default window title is "[i/n] <pane title>" when there are several tabs.
    static const QRegularExpression idx(QStringLiteral("^\\[(\\d+)/(\\d+)\\]"));
    const QRegularExpressionMatch m = idx.match(wt);
    if (m.hasMatch()) {
        const int i = m.captured(1).toInt(), n = m.captured(2).toInt();
        if (n == tabs.size() && i >= 1 && i <= n) {
            tab = tabs.at(i - 1);
            sel.how = QStringLiteral("title-index");
        }
    }
    if (tab < 0 && tabs.size() == 1) {
        tab = tabs.first();
        sel.how = QStringLiteral("single-tab");
    }
    // 2) The pane that has focus in the GUI session.
    if (tab < 0 && focusedPane) {
        if (const std::optional<int> f = focusedPane()) {
            for (const WezPane &p : panes)
                if (p.windowId == win && p.paneId == *f) { tab = p.tabId; sel.how = QStringLiteral("focused-pane"); break; }
        }
    }
    // 3) The tab whose active pane title appears in the window title (longest wins).
    if (tab < 0) {
        int bestLen = 0;
        for (int t : tabs) {
            const QString pt = activeOf(t).title.trimmed();
            if (!pt.isEmpty() && wt.contains(pt) && pt.size() > bestLen) { bestLen = pt.size(); tab = t; }
        }
        if (tab >= 0) sel.how = QStringLiteral("title-match");
    }
    if (tab < 0) {
        tab = tabs.first();
        sel.how = QStringLiteral("first-tab");
    }

    sel.pane = activeOf(tab);
    if (sel.pane.isZoomed) {
        sel.tabCols = sel.pane.cols;
        sel.tabRows = sel.pane.rows;
        sel.originCol = sel.originRow = 0;
    } else {
        for (const WezPane &p : panes) {
            if (p.windowId != win || p.tabId != tab)
                continue;
            sel.tabCols = std::max(sel.tabCols, p.leftCol + p.cols);
            sel.tabRows = std::max(sel.tabRows, p.topRow + p.rows);
        }
        sel.originCol = sel.pane.leftCol;
        sel.originRow = sel.pane.topRow;
    }
    sel.ok = true;
    return sel;
}

// ---------------------------------------------------------------- config

namespace {

QString stripLuaComments(const QString &lua)
{
    QString s = lua;
    static const QRegularExpression block(QStringLiteral("--\\[(=*)\\[.*?\\]\\1\\]"),
                                          QRegularExpression::DotMatchesEverythingOption);
    s.remove(block);
    static const QRegularExpression line(QStringLiteral("--[^\\n]*"));
    s.remove(line);
    return s;
}

// Extract (and remove from `s`) the last `key = { ... }` table body.
QString takeTable(QString &s, const QString &key)
{
    const QRegularExpression re(QStringLiteral("\\b%1\\s*=\\s*\\{").arg(key));
    QString body;
    QRegularExpressionMatchIterator it = re.globalMatch(s);
    int lastStart = -1, lastOpen = -1;
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        lastStart = m.capturedStart();
        lastOpen = m.capturedEnd() - 1;
    }
    if (lastStart < 0)
        return body;
    int depth = 0, end = -1;
    for (int i = lastOpen; i < s.size(); ++i) {
        if (s.at(i) == QLatin1Char('{')) ++depth;
        else if (s.at(i) == QLatin1Char('}') && --depth == 0) { end = i; break; }
    }
    if (end < 0)
        return body;
    body = s.mid(lastOpen + 1, end - lastOpen - 1);
    s.remove(lastStart, end - lastStart + 1);
    return body;
}

std::optional<QString> lastValue(const QString &s, const QString &key)
{
    // number, quoted string or bare word (true/false)
    const QRegularExpression re(QStringLiteral("(?<![\\w.])(?:config\\.|c\\.)?%1\\s*=\\s*(\"[^\"]*\"|'[^']*'|[-+]?[0-9.]+|\\w+)")
                                    .arg(key));
    std::optional<QString> v;
    QRegularExpressionMatchIterator it = re.globalMatch(s);
    while (it.hasNext()) {
        QString x = it.next().captured(1);
        if (x.size() >= 2 && (x.startsWith(QLatin1Char('"')) || x.startsWith(QLatin1Char('\''))))
            x = x.mid(1, x.size() - 2);
        v = x;
    }
    return v;
}

void setBool(const QString &s, const QString &key, bool *out)
{
    if (const auto v = lastValue(s, key)) {
        if (*v == QLatin1String("true")) *out = true;
        else if (*v == QLatin1String("false")) *out = false;
    }
}

void setDouble(const QString &s, const QString &key, double *out)
{
    if (const auto v = lastValue(s, key)) {
        bool ok = false;
        const double d = v->toDouble(&ok);
        if (ok && d > 0) *out = d;
    }
}

} // namespace

WezConfig parseWezConfig(const QString &luaIn)
{
    WezConfig c;
    QString s = stripLuaComments(luaIn);

    const QString frame = takeTable(s, QStringLiteral("window_frame"));
    if (!frame.isEmpty())
        setDouble(frame, QStringLiteral("font_size"), &c.frameFontSize);

    const QString pad = takeTable(s, QStringLiteral("window_padding"));
    if (!pad.isEmpty()) {
        if (const auto v = lastValue(pad, QStringLiteral("left"))) c.padLeft = *v;
        if (const auto v = lastValue(pad, QStringLiteral("right"))) c.padRight = *v;
        if (const auto v = lastValue(pad, QStringLiteral("top"))) c.padTop = *v;
        if (const auto v = lastValue(pad, QStringLiteral("bottom"))) c.padBottom = *v;
    }
    // Drop other tables that may contain font_size/font keys we don't want
    // (command palette, char select, key tables...).
    for (const char *k : {"command_palette_font_size", "char_select_font_size"})
        s.remove(QRegularExpression(QStringLiteral("\\b%1\\s*=\\s*[0-9.]+").arg(QLatin1String(k))));

    setDouble(s, QStringLiteral("font_size"), &c.fontSize);
    setBool(s, QStringLiteral("enable_tab_bar"), &c.enableTabBar);
    setBool(s, QStringLiteral("hide_tab_bar_if_only_one_tab"), &c.hideTabBarIfOnlyOneTab);
    setBool(s, QStringLiteral("use_fancy_tab_bar"), &c.fancyTabBar);
    setBool(s, QStringLiteral("tab_bar_at_bottom"), &c.tabBarAtBottom);

    // config.font = wezterm.font 'X' | wezterm.font('X') | wezterm.font { family = 'X' }
    // | wezterm.font_with_fallback { 'X', ... } | { { family = 'X' }, ... }
    static const QRegularExpression fontRe(QStringLiteral(
        "(?<![\\w.])(?:config\\.|c\\.)?font\\s*=\\s*wezterm\\.font(?:_with_fallback)?\\s*\\(?\\s*\\{?\\s*\\{?\\s*(?:family\\s*=\\s*)?[\"']([^\"']+)[\"']"));
    QRegularExpressionMatchIterator it = fontRe.globalMatch(s);
    while (it.hasNext())
        c.fontFamily = it.next().captured(1);
    return c;
}

double resolveWezLength(const QString &specIn, double cellPx, double dpi, double terminalPx)
{
    const QString spec = specIn.trimmed().toLower();
    static const QRegularExpression re(QStringLiteral("^([-+]?[0-9]*\\.?[0-9]+)\\s*(px|pt|cell|%)?$"));
    const QRegularExpressionMatch m = re.match(spec);
    if (!m.hasMatch())
        return 0;
    const double n = m.captured(1).toDouble();
    const QString unit = m.captured(2);
    if (unit == QLatin1String("pt")) return n * dpi / 72.0;
    if (unit == QLatin1String("cell")) return n * cellPx;
    if (unit == QLatin1String("%")) return n / 100.0 * terminalPx;
    return n;   // px or bare number
}

// ---------------------------------------------------------------- geometry

WezGeomOut computeWezGrid(const WezGeomIn &in)
{
    WezGeomOut out;
    const WezPane &p = in.sel.pane;
    const double scale = in.scale > 0 ? in.scale : 1;
    const double dpi = p.dpi > 0 ? p.dpi : 96.0 * scale;
    const int tabCols = std::max(in.sel.tabCols, p.cols);
    const int tabRows = std::max(in.sel.tabRows, p.rows);
    QStringList notes;

    // Cell size: WezTerm reports the pane's pixel size, which is cols * cell width.
    double cw = p.pixelWidth > 0 ? double(p.pixelWidth) / p.cols : 0;
    double ch = p.pixelHeight > 0 ? double(p.pixelHeight) / p.rows : 0;
    if (cw <= 0 || ch <= 0) {
        // Old wezterm without pixel sizes: assume default padding and no leftover.
        cw = std::floor(in.clientW / (tabCols + 2.0));
        ch = std::floor(in.clientH / (tabRows + 2.75));
        notes << QStringLiteral("cell-estimated");
    }

    double padL = resolveWezLength(in.cfg.padLeft, cw, dpi, tabCols * cw);
    double padR = resolveWezLength(in.cfg.padRight, cw, dpi, tabCols * cw);
    const double padT = resolveWezLength(in.cfg.padTop, ch, dpi, tabRows * ch);
    const double padB = resolveWezLength(in.cfg.padBottom, ch, dpi, tabRows * ch);

    // Tab bar height (wezterm-gui tab_bar_pixel_height_impl): the fancy bar is
    // ceil(1.75 * title font cell height); Roboto's line height is 2400/2048 em.
    const double framePt = in.cfg.frameFontSize > 0 ? in.cfg.frameFontSize : in.defaultFrameFontPt;
    const double fancyH = std::ceil(1.75 * std::ceil(framePt * dpi / 72.0 * (2400.0 / 2048.0)));
    const bool showBar = in.cfg.enableTabBar && !(in.cfg.hideTabBarIfOnlyOneTab && in.sel.tabCount <= 1);
    double tb = showBar ? (in.cfg.fancyTabBar ? fancyH : ch) : 0;

    // Sanity check against the real client height: the grid is laid out from the top
    // left and the leftover (< one cell) goes to the bottom/right.
    if (in.clientH > 0) {
        auto leftover = [&](double bar) { return in.clientH - (bar + padT + tabRows * ch + padB); };
        auto valid = [&](double bar) { const double l = leftover(bar); return l >= -1.5 && l < ch + 1.5; };
        if (!valid(tb)) {
            for (double alt : {0.0, ch, fancyH}) {
                if (valid(alt)) {
                    notes << QStringLiteral("tabbar %1->%2").arg(tb).arg(alt);
                    tb = alt;
                    break;
                }
            }
        }
    }
    if (in.clientW > 0) {
        auto valid = [&](double l, double r) {
            const double lo = in.clientW - (l + r + tabCols * cw);
            return lo >= -1.5 && lo < cw + 1.5;
        };
        if (!valid(padL, padR)) {
            const double alts[][2] = {{0, 0}, {cw, cw}, {cw / 2, cw / 2}, {cw, 0}, {0, cw}};
            for (const auto &a : alts) {
                if (valid(a[0], a[1])) {
                    notes << QStringLiteral("padL %1->%2").arg(padL).arg(a[0]);
                    padL = a[0];
                    padR = a[1];
                    break;
                }
            }
        }
    }

    const double gx = padL + in.sel.originCol * cw;
    const double gy = (in.cfg.tabBarAtBottom ? 0 : tb) + padT + in.sel.originRow * ch;

    GridInfo &g = out.grid;
    g.cols = p.cols;
    g.rows = p.rows;
    g.cw = cw / scale;
    g.ch = ch / scale;
    g.ox = (in.clientDx + gx) / scale;
    g.oy = (in.clientDy + gy) / scale;
    g.font = in.cfg.fontFamily;
    const double fontPx = in.cfg.fontSize * dpi / 72.0 / scale;
    g.fontPx = int(std::lround(std::min(fontPx, g.ch)));
    if (g.fontPx < 4) g.fontPx = 4;
    out.tabBarPx = tb;
    out.notes = notes.join(QStringLiteral("; "));
    return out;
}

QStringList wezConfigCandidates(const QString &home, const QString &exeDir,
                                const QString &configFileEnv, const QString &xdgConfigHome)
{
    QStringList c;
    if (!configFileEnv.isEmpty()) c << configFileEnv;
    if (!exeDir.isEmpty()) c << exeDir + QStringLiteral("/wezterm.lua");
    if (!xdgConfigHome.isEmpty()) c << xdgConfigHome + QStringLiteral("/wezterm/wezterm.lua");
    c << home + QStringLiteral("/.config/wezterm/wezterm.lua");
    c << home + QStringLiteral("/.wezterm.lua");
    c.removeDuplicates();
    return c;
}

} // namespace petterm
