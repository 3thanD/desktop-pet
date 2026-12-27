// End-to-end check of WezTermAdapter on Linux with a fake `wezterm` CLI.
#include "terminal.h"
#include "wezterm.h"
#include "debug.h"
#include <QJsonArray>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// Mac window bounds include the title bar (winfo_qt.cpp assumes 28 pt); elsewhere the
// compositor reports the client area.
#ifdef Q_OS_MACOS
static constexpr int kTitleBar = 28;
#else
static constexpr int kTitleBar = 0;
#endif

class TestWezAdapter : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QString log;

    void setList(const char *name) { qputenv("FAKE_WEZ_LIST", name); }

private slots:
    void initTestCase()
    {
        QVERIFY(tmp.isValid());
        log = tmp.filePath(QStringLiteral("calls.log"));
        qputenv("PET_WEZTERM", PET_TERM_TESTS_DIR "/fake_wezterm.sh");
        qputenv("FAKE_WEZ_DIR", PET_TERM_FIXTURES);
        qputenv("FAKE_WEZ_LOG", log.toUtf8());
        qputenv("PET_WEZTERM_RUNTIME_DIR", tmp.path().toUtf8());
        qputenv("PET_TERMINALS_JSON", tmp.filePath(QStringLiteral("terminals.json")).toUtf8());
        qputenv("HOME", tmp.path().toUtf8());   // no real wezterm.lua
        qunsetenv("WEZTERM_CONFIG_FILE");
        qunsetenv("XDG_CONFIG_HOME");
        // A live GUI socket for pid 4242.
        QFile s(tmp.filePath(QStringLiteral("gui-sock-4242")));
        QVERIFY(s.open(QIODevice::WriteOnly));
    }
    void registry()
    {
        const QList<TerminalAdapter *> a = terminalAdapters();
        QVERIFY(a.size() >= 2);
        QCOMPARE(a.first()->name(), QStringLiteral("wezterm"));
        Window w; w.app = QStringLiteral("wezterm-gui");
        QVERIFY(a.first()->matches(w));
        w.app = QStringLiteral("windowsterminal");
        QVERIFY(!a.first()->matches(w));
#ifndef Q_OS_WIN
        QVERIFY(!a.at(1)->matches(w));   // UIA only exists on Windows
        QVERIFY(knownUnsupportedTerminals().contains(QStringLiteral("windowsterminal")));
#endif
        QVERIFY(!knownUnsupportedTerminals().contains(QStringLiteral("wezterm-gui")));
    }
    void gridAndCells()
    {
        setList("wez_list_single.json");
        TerminalAdapter *wez = terminalAdapters().first();
        Window w;
        w.id = QStringLiteral("0x10");
        w.app = QStringLiteral("wezterm-gui");
        w.title = QStringLiteral("pwsh");
        w.pid = 4242;
        w.w = 742; w.h = 535 + kTitleBar;   // client geometry (Linux compositors report the client)
        const auto gi = wez->gridInfo(w, 1.0);
        QVERIFY(std::holds_alternative<GridInfo>(gi));
        const GridInfo g = std::get<GridInfo>(gi);
        QCOMPARE(g.cols, 80);
        QCOMPARE(g.rows, 24);
        QCOMPARE(g.cw, 9.0);
        QCOMPARE(g.ch, 20.0);
        QCOMPARE(g.ox, 9.0);
        QCOMPARE(g.oy, 44.0 + kTitleBar);   // fancy tab bar with the non-Windows 12pt title font: ceil(1.75*19) = 34, + 10 padding
        const auto cells = wez->readCells(w, g);
        QVERIFY(cells.has_value());
        QCOMPARE(cells->size(), 24);
        QCOMPARE(cells->at(0), QStringLiteral("pane 0 says hello world"));
        QCOMPARE(cells->at(2), QStringLiteral("  second line with words"));
        QFile f(log);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString calls = QString::fromUtf8(f.readAll());
        QVERIFY2(calls.contains(QStringLiteral("cli list --format json SOCK=") + tmp.filePath(QStringLiteral("gui-sock-4242"))),
                 qPrintable(calls));
        QVERIFY(calls.contains(QStringLiteral("cli get-text --pane-id 0")));
        QVERIFY(!calls.contains(QStringLiteral("list-clients")));
    }
    void diagnostics()
    {
        setList("wez_list_single.json");
        Window w; w.id = QStringLiteral("0x13"); w.app = QStringLiteral("wezterm-gui"); w.title = QStringLiteral("pwsh");
        w.pid = 4242; w.w = 742; w.h = 535 + kTitleBar;
        const QJsonObject o = petterm::describeTerminal(w, 1.0);
        QCOMPARE(o.value(QStringLiteral("terminal")).toString(), QStringLiteral("wezterm"));
        QCOMPARE(o.value(QStringLiteral("cols")).toInt(), 80);
        QCOMPARE(o.value(QStringLiteral("firstRows")).toArray().at(0).toString(), QStringLiteral("pane 0 says hello world"));
        Window a; a.app = QStringLiteral("alacritty");
        QCOMPARE(petterm::describeTerminal(a, 1.0).value(QStringLiteral("error")).toString(), QStringLiteral("unsupported-terminal"));
    }
    void calibrationNudges()
    {
        setList("wez_list_single.json");
        QFile c(tmp.filePath(QStringLiteral("terminals.json")));
        QVERIFY(c.open(QIODevice::WriteOnly));
        c.write(R"({"wezterm": {"dx": 1.5, "dy": -2}})");
        c.close();
        Window w; w.id = QStringLiteral("0x11"); w.app = QStringLiteral("wezterm-gui"); w.title = QStringLiteral("pwsh");
        w.pid = 4242; w.w = 742; w.h = 535 + kTitleBar;
        const GridInfo g = std::get<GridInfo>(terminalAdapters().first()->gridInfo(w, 1.0));
        QCOMPARE(g.ox, 10.5);
        QCOMPARE(g.oy, 42.0 + kTitleBar);
        QFile::remove(c.fileName());
    }
    void missingCliMeansNoRemoteControl()
    {
        qputenv("PET_WEZTERM", "/nonexistent/wezterm");
        Window w; w.app = QStringLiteral("wezterm-gui"); w.pid = 1; w.w = 100; w.h = 100;
        const auto gi = terminalAdapters().first()->gridInfo(w, 1.0);
        QVERIFY(std::holds_alternative<QString>(gi));
        QCOMPARE(std::get<QString>(gi), QStringLiteral("no-remote-control"));
        qputenv("PET_WEZTERM", PET_TERM_TESTS_DIR "/fake_wezterm.sh");
    }
    void failingCliMeansNoRemoteControl()
    {
        setList("does_not_exist.json");   // cat fails -> non-zero exit... and empty output
        Window w; w.id = QStringLiteral("0x12"); w.app = QStringLiteral("wezterm-gui"); w.pid = 4242; w.w = 742; w.h = 535 + kTitleBar;
        const auto gi = terminalAdapters().first()->gridInfo(w, 1.0);
        QVERIFY(std::holds_alternative<QString>(gi));
        QCOMPARE(std::get<QString>(gi), QStringLiteral("no-remote-control"));
    }
};

QTEST_GUILESS_MAIN(TestWezAdapter)
#include "test_wezterm_adapter.moc"
