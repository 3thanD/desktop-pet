// Compat-layer tests: the shared pet QML loads unchanged (no QML warnings at
// all), windows map with the right input regions, IPC calls work, and the
// Process / FileView semantics PetCore relies on hold.
// Run under QT_QPA_PLATFORM=offscreen with DESKTOP_PET_HELPER = the stub helper.
#include "compathost.h"
#include "io.h"
#include "quickshell.h"
#include "register.h"
#include "wayland.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

static QStringList g_warnings;
static QtMessageHandler g_prev = nullptr;
static void handler(QtMsgType t, const QMessageLogContext &c, const QString &m) {
    // Qt 6.12+ warns that PetBuddy's own `enabled` property shadows Item.enabled. The
    // shadowing is intended and PetBuddy.qml is a shared file, so this one is expected.
    const bool knownShadow = qstrcmp(c.category, "qt.qml.propertyCache.append") == 0 &&
                             m.contains(QLatin1String("Member enabled of the object PetBuddy"));
#ifdef Q_OS_MACOS
    // With host: null PetCore falls back to "monospace", which macOS lacks, so Qt scans the
    // font aliases once and says so. The real app's MacHost uses the system UI font.
    const bool knownFontScan = qstrcmp(c.category, "qt.qpa.fonts") == 0 &&
                               m.startsWith(QLatin1String("Populating font family aliases"));
#else
    const bool knownFontScan = false;
#endif
    if (knownShadow || knownFontScan) { if (g_prev) g_prev(t, c, m); return; }
    if (t == QtWarningMsg || t == QtCriticalMsg || t == QtFatalMsg) g_warnings << m;
    if (g_prev) g_prev(t, c, m);
}

static QString repo(const QString &f) { return QStringLiteral(DESKTOP_PET_REPO_ROOT "/") + f; }

class TstCompat : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
    QQmlEngine *m_engine = nullptr;
    QObject *m_core = nullptr;

    PanelWindow *windowNamed(const QString &ns) {
        for (PanelWindow *w : CompatHost::instance()->windows())
            if (w->layerNamespace() == ns) return w;
        return nullptr;
    }
    QString ipc(const QString &method, const QStringList &args = {}) {
        QString result, error;
        bool ok = CompatHost::instance()->invokeIpc(QStringLiteral("desktoppet"), method, args, &result, &error);
        return ok ? result : QStringLiteral("ERROR: ") + error;
    }

private slots:
    void initTestCase() {
        QVERIFY(m_home.isValid());
        qputenv("HOME", m_home.path().toUtf8());
        qputenv("XDG_RUNTIME_DIR", m_home.path().toUtf8());
        QVERIFY2(!CompatHost::instance()->helperPath().isEmpty(), "set DESKTOP_PET_HELPER to the stub helper");
        g_prev = qInstallMessageHandler(handler);
        QuickshellCompat::registerTypes();
        m_engine = new QQmlEngine(this);
        QuickshellCompat::installImageProvider(m_engine);
    }

    void cleanupTestCase() {
        delete m_core;
        m_core = nullptr;
    }

    // ---------------------------------------------------------- pure logic
    void processPlan() {
        using P = QsCompatProcess::Plan;
        const QString helper = CompatHost::instance()->helperPath();
        auto p = QsCompatProcess::plan({"python3", "-I", "/x/scripts/helper.py", "geom", "0x1"});
        QCOMPARE(p.kind, P::Exec);
        QCOMPARE(p.program, helper);
        QCOMPARE(p.args, QStringList({"geom", "0x1"}));
        QCOMPARE(QsCompatProcess::plan({"cp", "-f", "a", "b"}).kind, P::Copy);
        QCOMPARE(QsCompatProcess::plan({"mkdir", "-p", "/tmp/x"}).kind, P::Mkdir);
        p = QsCompatProcess::plan({"notify-send", "-a", "Desktop Pet", "Title", "Body"});
        QCOMPARE(p.kind, P::Notify);
        QCOMPARE(p.args, QStringList({"Title", "Body"}));
        QCOMPARE(QsCompatProcess::plan({"/opt/pet/bin/desktop-pet", "off"}).kind, P::PetOff);
        QCOMPARE(QsCompatProcess::plan({}).kind, P::Unsupported);
    }

    void monitorNameFallback() {
        const QString real = QGuiApplication::primaryScreen()->name();
        const QByteArray ok = "{\"ok\":true,\"monitor\":\"" + real.toUtf8() + "\"}";
        QCOMPARE(QsCompatProcess::fixMonitorName(ok), ok);
        const QJsonObject fixed =
            QJsonDocument::fromJson(QsCompatProcess::fixMonitorName("{\"ok\":true,\"monitor\":\"DELL U2720Q (2)\"}")).object();
        QCOMPARE(fixed.value("monitor").toString(), real);
        QCOMPARE(QsCompatProcess::fixMonitorName("not json"), QByteArray("not json"));
    }

    // ---------------------------------------------------------- Process / FileView via QML
    void processRunsHelperAndSignalsInOrder() {
        QQmlComponent c(m_engine);
        c.setData("import QtQuick\nimport Quickshell.Io\n"
                  "Process { id: p; property var log: []\n"
                  "  command: ['python3', '-I', '/nowhere/helper.py', 'monitor']\n"
                  "  stdout: StdioCollector { onStreamFinished: p.log = p.log.concat(['stream:' + p.running + ':' + text.trim()]) }\n"
                  "  onExited: function (code) { p.log = p.log.concat(['exit:' + code]) } }",
                  QUrl("qrc:/test/proc.qml"));
        QScopedPointer<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        o->setProperty("running", true);
        QTRY_COMPARE(o->property("log").toStringList().size(), 2);
        const QStringList log = o->property("log").toStringList();
        QVERIFY(log.at(0).startsWith("stream:false:{"));   // running already false in the handler
        QVERIFY(log.at(0).contains("\"monitor\""));
        QCOMPARE(log.at(1), QStringLiteral("exit:0"));
    }

    void processNativeRewrites() {
        QSignalSpy notify(CompatHost::instance(), &CompatHost::notifyRequested);
        QSignalSpy off(CompatHost::instance(), &CompatHost::petOffRequested);
        const QString d = m_home.path() + "/a/b/c";
        QFile src(m_home.path() + "/src.txt");
        QVERIFY(src.open(QIODevice::WriteOnly));
        src.write("hi");
        src.close();
        QQmlComponent c(m_engine);
        c.setData(QString("import QtQuick\nimport Quickshell.Io\nItem { id: r\n"
                          " property int done: 0\n"
                          " Process { command: ['mkdir', '-p', '%1']; running: true; onExited: r.done++ }\n"
                          " Process { command: ['cp', '-f', '%2', '%2.copy']; running: true; onExited: r.done++ }\n"
                          " Process { command: ['notify-send', '-a', 'Desktop Pet', 'T', 'B']; running: true; onExited: r.done++ }\n"
                          " Process { command: ['/x/bin/desktop-pet', 'off']; running: true; onExited: r.done++ }\n}")
                      .arg(d, src.fileName()).toUtf8(),
                  QUrl("qrc:/test/native.qml"));
        QScopedPointer<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        QTRY_COMPARE(o->property("done").toInt(), 4);
        QVERIFY(QDir(d).exists());
        QVERIFY(QFile::exists(src.fileName() + ".copy"));
        QCOMPARE(notify.count(), 1);
        QCOMPARE(notify.at(0).at(0).toString(), QStringLiteral("T"));
        QCOMPARE(off.count(), 1);
    }

    void fileViewSemantics() {
        const QString path = m_home.path() + "/fv/sub/cfg.json";
        QQmlComponent c(m_engine);
        c.setData(QString("import QtQuick\nimport Quickshell.Io\n"
                          "FileView { property int loads: 0; property int fails: 0; property int changes: 0\n"
                          " path: '%1'; watchChanges: true; atomicWrites: true; printErrors: false\n"
                          " onLoaded: loads++; onLoadFailed: fails++; onFileChanged: { changes++; reload() } }")
                      .arg(path).toUtf8(),
                  QUrl("qrc:/test/fv.qml"));
        QScopedPointer<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        QTRY_COMPARE(o->property("fails").toInt(), 1);   // missing file -> loadFailed
        QMetaObject::invokeMethod(o.data(), "setText", Q_ARG(QString, QStringLiteral("{\"a\":1}\n")));
        QVERIFY(QFile::exists(path));                     // parent dirs created
        QTest::qWait(400);
        QCOMPARE(o->property("changes").toInt(), 0);      // own write is not a change
        {
            QFile f(path + ".tmp");
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("{\"a\":2}\n");
            f.close();
            QFile::remove(path);
            QVERIFY(QFile::rename(path + ".tmp", path));   // external atomic replace
        }
        QTRY_VERIFY(o->property("changes").toInt() >= 1);
        QTRY_VERIFY(o->property("loads").toInt() >= 1);
        QString text;
        QMetaObject::invokeMethod(o.data(), "text", Q_RETURN_ARG(QString, text));
        QCOMPARE(text, QStringLiteral("{\"a\":2}\n"));
    }

    // ---------------------------------------------------------- shared files
    void sharedStandaloneFilesLoad_data() {
        QTest::addColumn<QString>("file");
        QTest::newRow("PetStore") << "PetStore.qml";
        QTest::newRow("PetBuddy") << "PetBuddy.qml";
    }
    void sharedStandaloneFilesLoad() {
        QFETCH(QString, file);
        g_warnings.clear();
        QQmlComponent c(m_engine, QUrl::fromLocalFile(repo(file)));
        QScopedPointer<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        QTest::qWait(300);
        QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join('\n')));
    }

    void petCoreLoadsWithoutWarnings() {
        g_warnings.clear();
        QQmlComponent c(m_engine);
        c.setData(QString("import QtQuick\nimport Quickshell\nimport \"%1\"\n"
                          "ShellRoot { property alias core: core\n PetCore { id: core; host: null; pluginDir: '%2' } }")
                      .arg(QUrl::fromLocalFile(QStringLiteral(DESKTOP_PET_REPO_ROOT)).toString(),
                           QStringLiteral(DESKTOP_PET_REPO_ROOT))
                      .toUtf8(),
                  QUrl::fromLocalFile(m_home.path() + "/shell.qml"));
        m_core = c.create();
        QVERIFY2(m_core, qPrintable(c.errorString()));
        QTRY_VERIFY_WITH_TIMEOUT(CompatHost::instance()->hasIpcTarget("desktoppet"), 2000);
        PanelWindow *pet = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((pet = windowNamed("desktop-pet")) && pet->isShown(), 3000);
        QTest::qWait(1500);   // a few brain ticks, store load, egg animation
        QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join('\n')));
    }

    void windowsHaveTheRightShape() {
        PanelWindow *pet = windowNamed("desktop-pet");
        PanelWindow *overlay = windowNamed("desktop-pet-overlay");
        PanelWindow *menu = windowNamed("desktop-pet-menu");
        PanelWindow *ball = windowNamed("desktop-pet-ball");
        QVERIFY(pet && overlay && menu && ball);
        const Qt::WindowFlags f = pet->window()->flags();
        QVERIFY(f & Qt::FramelessWindowHint);
        QVERIFY(f & Qt::WindowStaysOnTopHint);
        QVERIFY(f & Qt::Tool);
        QVERIFY(f & Qt::WindowDoesNotAcceptFocus);
        QVERIFY(!pet->inputTransparent());
        QVERIFY(!pet->inputRect().isEmpty());                         // Region { item: hitBox }
        QVERIFY(pet->window()->geometry().contains(pet->window()->geometry().topLeft() + pet->inputRect().center()));
        QVERIFY(overlay->isShown() && overlay->inputTransparent());   // Region {} = click-through
#ifdef Q_OS_MACOS
        // macOS has no input masks: updateMacWindow() toggles ignoresMouseEvents instead of the flag.
        QVERIFY(!(overlay->window()->flags() & Qt::WindowTransparentForInput));
#else
        QVERIFY(overlay->window()->flags() & Qt::WindowTransparentForInput);
#endif
        QVERIFY(!menu->isShown());
        QVERIFY(!ball->isShown());
        QCOMPARE(pet->window()->size(), QSize(pet->implicitWidth(), pet->implicitHeight()));
        // position = screen origin + margins (anchors top/left)
        QScreen *s = QGuiApplication::primaryScreen();
        QCOMPARE(pet->window()->x(), s->geometry().x() + pet->margins()->m_left);
    }

    void ipcRoundTrips() {
        QCOMPARE(ipc("ping"), QStringLiteral("ok"));
        const QJsonObject st = QJsonDocument::fromJson(ipc("status").toUtf8()).object();
        QCOMPARE(st.value("pet").toString(), QStringLiteral("slime"));
        QVERIFY(st.contains("hunger"));
        QCOMPARE(ipc("feed"), QStringLiteral("ok"));
        QCOMPARE(ipc("bubble", {"hi there"}), QStringLiteral("ok"));
        QCOMPARE(ipc("moveTo", {"10", "20"}), QStringLiteral("ok"));
        QVERIFY(ipc("nope").startsWith("ERROR: no such function"));
        QVERIFY(ipc("bubble").startsWith("ERROR: wrong number"));
        QVERIFY(ipc("deleteLater").startsWith("ERROR"));   // C++ base methods are not exposed
    }

    void menuTakesFocusAndOverlays() {
        PanelWindow *menu = windowNamed("desktop-pet-menu");
        QCOMPARE(ipc("menu"), QStringLiteral("ok"));
        QTRY_VERIFY(menu->isShown());
        QVERIFY(!(menu->window()->flags() & Qt::WindowDoesNotAcceptFocus));
        QScreen *s = QGuiApplication::primaryScreen();
        QCOMPARE(menu->window()->geometry(), s->geometry());           // all four anchors
        QVERIFY(!menu->inputTransparent());
    }

    void hideAllWindows() {
        PanelWindow *pet = windowNamed("desktop-pet");
        CompatHost::instance()->setFullscreenHidden(true);
        QTRY_VERIFY(!pet->isShown());
        CompatHost::instance()->setFullscreenHidden(false);
        QTRY_VERIFY(pet->isShown());
        CompatHost::instance()->setUserHidden(true);
        QTRY_VERIFY(!pet->isShown());
        CompatHost::instance()->setUserHidden(false);
        QTRY_VERIFY(pet->isShown());
    }

    void stateIsSaved() {
        QCOMPARE(ipc("save"), QStringLiteral("ok"));
        const QString state = m_home.path() + "/.local/state/desktop-pet/state.json";
        QTRY_VERIFY(QFile::exists(state));
        QVERIFY(QFile::exists(m_home.path() + "/.local/state/desktop-pet/status.json"));
        QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join('\n')));
    }
};

QTEST_MAIN(TstCompat)
#include "tst_compat.moc"
