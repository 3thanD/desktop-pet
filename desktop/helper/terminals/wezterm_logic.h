// Pure WezTerm logic (no processes, no Win32): parse `wezterm cli` JSON, pick the
// visible pane, parse the bits of wezterm.lua that move the grid, and compute where
// the cell grid sits inside the window. Unit-tested on Linux.
#pragma once
#include "terminal.h"
#include <QByteArray>
#include <QList>
#include <QString>
#include <functional>
#include <optional>

namespace petterm {

// One entry of `wezterm cli list --format json` (wezterm/src/cli/list.rs CliListResultItem).
struct WezPane {
    int windowId = -1, tabId = -1, paneId = -1;
    QString workspace;
    int rows = 0, cols = 0;
    int pixelWidth = 0, pixelHeight = 0;   // may be 0 when unknown
    int dpi = 0;                           // may be 0 when unknown
    QString title, tabTitle, windowTitle;
    int leftCol = 0, topRow = 0;           // offset of the pane inside its tab, in cells
    bool isActive = false, isZoomed = false;
};

QList<WezPane> parseWezList(const QByteArray &json, bool *ok = nullptr);

// `wezterm cli list-clients --format json`: focused_pane_id of the most recently
// active client (smallest idle_time), if any.
std::optional<int> parseFocusedPane(const QByteArray &json);

struct WezSelection {
    bool ok = false;
    QString error;           // "unsupported-layout" when the window can't be matched
    WezPane pane;
    int tabCount = 0;        // tabs in the chosen window
    int tabCols = 0, tabRows = 0;   // size of the whole tab area in cells
    int originCol = 0, originRow = 0;   // pane offset inside the tab area (cells)
    QString how;             // which rule picked the tab (for debugging)
};

// windowTitle is the native window title. focusedPane is only called when the title
// doesn't identify the active tab (it runs `wezterm cli list-clients`).
WezSelection selectWezPane(const QList<WezPane> &panes, const QString &windowTitle,
                           const std::function<std::optional<int>()> &focusedPane = {});

// The subset of wezterm.lua that affects geometry. Defaults are WezTerm's defaults.
struct WezConfig {
    QString fontFamily = QStringLiteral("JetBrains Mono");
    double fontSize = 12.0;            // pt
    QString padLeft = QStringLiteral("1cell"), padRight = QStringLiteral("1cell");
    QString padTop = QStringLiteral("0.5cell"), padBottom = QStringLiteral("0.5cell");
    bool enableTabBar = true;
    bool hideTabBarIfOnlyOneTab = false;
    bool fancyTabBar = true;
    bool tabBarAtBottom = false;
    double frameFontSize = 0;          // pt; 0 = platform default (10 Windows, 12 elsewhere)
};

// Best-effort, regex based: wezterm.lua is a program, so anything computed at runtime
// is missed and the defaults stay (the client-size sanity check below repairs most of it).
WezConfig parseWezConfig(const QString &lua);

// "2", "2px" -> px; "1pt" -> dpi; "0.5cell" -> cell; "10%" -> of terminalPx.
double resolveWezLength(const QString &spec, double cellPx, double dpi, double terminalPx);

struct WezGeomIn {
    WezSelection sel;
    WezConfig cfg;
    double clientW = 0, clientH = 0;     // client area size, physical px
    double clientDx = 0, clientDy = 0;   // client origin minus window-frame origin, physical px
    double scale = 1;                    // physical px per logical px
    double defaultFrameFontPt = 12;      // 10 on Windows
};

struct WezGeomOut {
    GridInfo grid;
    double tabBarPx = 0;                 // physical px used for the tab bar
    QString notes;                       // which corrections were applied
};

WezGeomOut computeWezGrid(const WezGeomIn &in);

// Config file search order of WezTerm itself (first existing file wins).
QStringList wezConfigCandidates(const QString &home, const QString &exeDir,
                                const QString &configFileEnv, const QString &xdgConfigHome);

} // namespace petterm
