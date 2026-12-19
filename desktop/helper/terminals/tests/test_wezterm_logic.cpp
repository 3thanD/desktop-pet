#include "wezterm_logic.h"
#include <QFile>
#include <QtTest>

using namespace petterm;

static QByteArray fixture(const char *name)
{
    QFile f(QStringLiteral(PET_TERM_FIXTURES "/") + QLatin1String(name));
    if (!f.open(QIODevice::ReadOnly))
        qFatal("missing fixture %s", name);
    return f.readAll();
}

static WezGeomIn baseIn(const WezSelection &sel)
{
    WezGeomIn in;
    in.sel = sel;
    in.scale = 1;
    in.defaultFrameFontPt = 10;   // Windows
    return in;
}

class TestWezLogic : public QObject {
    Q_OBJECT
private slots:
    void parsesListJson()
    {
        bool ok = false;
        const QList<WezPane> p = parseWezList(fixture("wez_list_single.json"), &ok);
        QVERIFY(ok);
        QCOMPARE(p.size(), 1);
        QCOMPARE(p[0].cols, 80);
        QCOMPARE(p[0].rows, 24);
        QCOMPARE(p[0].pixelWidth, 720);
        QCOMPARE(p[0].pixelHeight, 480);
        QCOMPARE(p[0].dpi, 96);
        QVERIFY(p[0].isActive);
        QVERIFY(!parseWezList("not json", &ok).size());
        QVERIFY(!ok);
    }
    void minimalOldFormatStillParses()
    {
        // The docs' minimal example (no pixel sizes, no is_active).
        const QByteArray j = R"([{"window_id":0,"tab_id":0,"pane_id":0,"workspace":"default",
            "size":{"rows":24,"cols":80},"title":"t","cwd":""}])";
        const QList<WezPane> p = parseWezList(j);
        QCOMPARE(p.size(), 1);
        QCOMPARE(p[0].pixelWidth, 0);
    }
    void focusedPaneFromClients()
    {
        const auto f = parseFocusedPane(fixture("wez_clients.json"));
        QVERIFY(f.has_value());
        QCOMPARE(*f, 2);   // the CLI client with null focus is ignored
    }
    void selectsWindowAndTabByTitleIndex()
    {
        const QList<WezPane> p = parseWezList(fixture("wez_list_tabs.json"));
        bool focusCalled = false;
        const WezSelection s = selectWezPane(p, QStringLiteral("[2/2] vim notes.txt"), [&]() {
            focusCalled = true;
            return std::optional<int>();
        });
        QVERIFY(s.ok);
        QCOMPARE(s.pane.paneId, 2);
        QCOMPARE(s.tabCount, 2);
        QCOMPARE(s.how, QStringLiteral("title-index"));
        QVERIFY(!focusCalled);
        // Other window matched by exact title.
        QCOMPARE(selectWezPane(p, QStringLiteral("pwsh")).pane.paneId, 0);
        // Unknown title with two windows: refuse rather than guess.
        QVERIFY(!selectWezPane(p, QStringLiteral("something else")).ok);
    }
    void fallsBackToFocusedPaneThenTitle()
    {
        QList<WezPane> p = parseWezList(fixture("wez_list_tabs.json"));
        for (WezPane &x : p) if (x.windowId == 1) x.windowTitle = QStringLiteral("custom");
        WezSelection s = selectWezPane(p, QStringLiteral("custom"), [] { return std::optional<int>(1); });
        QCOMPARE(s.pane.paneId, 1);
        QCOMPARE(s.how, QStringLiteral("focused-pane"));
        for (WezPane &x : p) if (x.windowId == 1) x.windowTitle = QStringLiteral("btop - custom");
        s = selectWezPane(p, QStringLiteral("btop - custom"), [] { return std::optional<int>(); });
        QCOMPARE(s.pane.paneId, 1);
        QCOMPARE(s.how, QStringLiteral("title-match"));
    }
    void splitPaneOrigin()
    {
        const WezSelection s = selectWezPane(parseWezList(fixture("wez_list_split.json")), QStringLiteral("right-top"));
        QVERIFY(s.ok);
        QCOMPARE(s.pane.paneId, 1);
        QCOMPARE(s.originCol, 40);
        QCOMPARE(s.originRow, 0);
        QCOMPARE(s.tabCols, 80);
        QCOMPARE(s.tabRows, 24);
    }
    void zoomedPaneWins()
    {
        const WezSelection s = selectWezPane(parseWezList(fixture("wez_list_zoom.json")), QStringLiteral("zoomed"));
        QCOMPARE(s.pane.paneId, 0);
        QCOMPARE(s.originCol, 0);
        QCOMPARE(s.tabCols, 80);
    }
    void parsesConfig()
    {
        const WezConfig c = parseWezConfig(QString::fromUtf8(fixture("wezterm_sample.lua")));
        QCOMPARE(c.fontFamily, QStringLiteral("Fira Code"));
        QCOMPARE(c.fontSize, 13.5);
        QCOMPARE(c.frameFontSize, 11.0);
        QVERIFY(c.hideTabBarIfOnlyOneTab);
        QVERIFY(!c.fancyTabBar);
        QVERIFY(!c.tabBarAtBottom);   // inside a block comment
        QCOMPARE(c.padLeft, QStringLiteral("2"));
        QCOMPARE(c.padRight, QStringLiteral("2px"));
        QCOMPARE(c.padTop, QStringLiteral("0.25cell"));
        QCOMPARE(c.padBottom, QStringLiteral("0"));
        const WezConfig d = parseWezConfig(QString());
        QCOMPARE(d.fontFamily, QStringLiteral("JetBrains Mono"));
        QCOMPARE(d.padLeft, QStringLiteral("1cell"));
        const WezConfig r = parseWezConfig(QStringLiteral("return { font = wezterm.font('Hack'), font_size = 10, enable_tab_bar = false }"));
        QCOMPARE(r.fontFamily, QStringLiteral("Hack"));
        QCOMPARE(r.fontSize, 10.0);
        QVERIFY(!r.enableTabBar);
    }
    void lengths()
    {
        QCOMPARE(resolveWezLength(QStringLiteral("1cell"), 9, 96, 720), 9.0);
        QCOMPARE(resolveWezLength(QStringLiteral("0.5cell"), 20, 96, 480), 10.0);
        QCOMPARE(resolveWezLength(QStringLiteral("2"), 9, 96, 720), 2.0);
        QCOMPARE(resolveWezLength(QStringLiteral("3px"), 9, 96, 720), 3.0);
        QCOMPARE(resolveWezLength(QStringLiteral("72pt"), 9, 144, 720), 144.0);
        QCOMPARE(resolveWezLength(QStringLiteral("10%"), 9, 96, 720), 72.0);
        QCOMPARE(resolveWezLength(QStringLiteral("junk"), 9, 96, 720), 0.0);
    }
    void defaultsAt100Percent()
    {
        // Windows defaults: native title bar (client 1px/31px into the DWM frame),
        // padding 1cell/0.5cell, fancy tab bar ceil(1.75*ceil(10pt@96dpi*1.1719)) = 28.
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_single.json")), QStringLiteral("pwsh")));
        in.clientW = 9 + 720 + 9 + 4;
        in.clientH = 28 + 10 + 480 + 10 + 7;
        in.clientDx = 1;
        in.clientDy = 31;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.tabBarPx, 28.0);
        QCOMPARE(o.grid.cw, 9.0);
        QCOMPARE(o.grid.ch, 20.0);
        QCOMPARE(o.grid.ox, 10.0);
        QCOMPARE(o.grid.oy, 69.0);
        QCOMPARE(o.grid.cols, 80);
        QCOMPARE(o.grid.rows, 24);
        QCOMPARE(o.grid.font, QStringLiteral("JetBrains Mono"));
        QCOMPARE(o.grid.fontPx, 16);
        QVERIFY2(o.notes.isEmpty(), qPrintable(o.notes));
    }
    void hiDpi150()
    {
        // dpi 144, cell 14x30: tab bar ceil(1.75*ceil(20*1.1719=23.4)) = 42.
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_hidpi.json")), QStringLiteral("cmd")));
        in.scale = 1.5;
        in.clientW = 14 + 1400 + 14 + 6;
        in.clientH = 42 + 15 + 900 + 15 + 5;
        in.clientDx = 1;
        in.clientDy = 45;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.tabBarPx, 42.0);
        QVERIFY(qAbs(o.grid.cw - 14 / 1.5) < 1e-9);
        QVERIFY(qAbs(o.grid.ch - 20.0) < 1e-9);
        QVERIFY(qAbs(o.grid.ox - 15 / 1.5) < 1e-9);
        QVERIFY(qAbs(o.grid.oy - (45 + 42 + 15) / 1.5) < 1e-9);
        QCOMPARE(o.grid.fontPx, 16);   // 12pt
    }
    void hiddenTabBarIsDetectedFromClientHeight()
    {
        // Config says nothing (we couldn't parse it) but the tab bar is hidden.
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_single.json")), QStringLiteral("pwsh")));
        in.clientW = 9 + 720 + 9 + 4;
        in.clientH = 10 + 480 + 10 + 7;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.tabBarPx, 0.0);
        QCOMPARE(o.grid.oy, 10.0);
        QVERIFY(o.notes.contains(QStringLiteral("tabbar")));
    }
    void zeroPaddingDetectedFromClientWidth()
    {
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_single.json")), QStringLiteral("pwsh")));
        in.clientW = 720 + 3;
        in.clientH = 28 + 10 + 480 + 10;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.grid.ox, 0.0);
    }
    void configuredRetroBarAndPadding()
    {
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_tabs.json")), QStringLiteral("[2/2] vim notes.txt")));
        in.cfg = parseWezConfig(QString::fromUtf8(fixture("wezterm_sample.lua")));
        // 2 tabs -> retro tab bar shown, one cell (20px) high; pad top 0.25cell = 5, left 2.
        in.clientW = 2 + 900 + 2 + 1;
        in.clientH = 20 + 5 + 600 + 0 + 3;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.tabBarPx, 20.0);
        QCOMPARE(o.grid.ox, 2.0);
        QCOMPARE(o.grid.oy, 25.0);
        QCOMPARE(o.grid.font, QStringLiteral("Fira Code"));
        QCOMPARE(o.grid.fontPx, 18);   // 13.5pt = 18px
    }
    void splitPaneGeometry()
    {
        WezGeomIn in = baseIn(selectWezPane(parseWezList(fixture("wez_list_split.json")), QStringLiteral("right-top")));
        in.clientW = 9 + 720 + 9;
        in.clientH = 28 + 10 + 480 + 10;
        const WezGeomOut o = computeWezGrid(in);
        QCOMPARE(o.grid.ox, 9.0 + 40 * 9);
        QCOMPARE(o.grid.oy, 38.0);
        QCOMPARE(o.grid.cols, 40);
        QCOMPARE(o.grid.rows, 11);
    }
    void configSearchOrder()
    {
        const QStringList c = wezConfigCandidates(QStringLiteral("/h"), QStringLiteral("/opt/wez"), QString(), QString());
        QCOMPARE(c, (QStringList{QStringLiteral("/opt/wez/wezterm.lua"), QStringLiteral("/h/.config/wezterm/wezterm.lua"),
                                 QStringLiteral("/h/.wezterm.lua")}));
    }
};

QTEST_APPLESS_MAIN(TestWezLogic)
#include "test_wezterm_logic.moc"
