// DesktopPet: the shared PetCore.qml running on plain Qt Quick through the
// Quickshell compat layer, plus a tray icon and a local IPC server.
//
//   DesktopPet                 start (or show the running pet)
//   DesktopPet <method> [args] talk to the running pet (feed, fetch, status, ...)
//
// Environment knobs (mostly for tests):
//   DESKTOP_PET_HELPER        path of pet-helper (default: next to the exe)
//   DESKTOP_PET_IPC_NAME      IPC server name (default desktop-pet-<username>)
//   DESKTOP_PET_GRAPHICS      software | opengl | d3d11 | auto (Windows default: software)
//   DESKTOP_PET_FULLSCREEN    native | helper | off; DESKTOP_PET_FULLSCREEN_MS poll interval
//   DESKTOP_PET_STRICT_QML=1  exit with code 3 on the first QML warning
#include "ipc.h"
#include "petapp.h"
#include "win_native.h"

#include "register.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSGRendererInterface>

#include <cstdio>
#include <cstring>

namespace {

QtMessageHandler g_prevHandler = nullptr;
bool g_strict = false;

bool isQmlMessage(const QMessageLogContext &ctx, const QString &msg) {
    const QString file = QString::fromUtf8(ctx.file ? ctx.file : "");
    const QString cat = QString::fromUtf8(ctx.category ? ctx.category : "");
    return file.endsWith(QLatin1String(".qml")) || file.endsWith(QLatin1String(".js")) || cat == QLatin1String("qml") ||
           cat == QLatin1String("js") || msg.contains(QLatin1String("qrc:/pet/")) ||
           msg.contains(QLatin1String(".qml:"));
}

void messageHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
    if (g_strict && type != QtDebugMsg && type != QtInfoMsg && isQmlMessage(ctx, msg)) {
        std::fprintf(stderr, "STRICT-QML: %s\n", msg.toUtf8().constData());
        std::fflush(stderr);
        QMetaObject::invokeMethod(qApp, [] { QCoreApplication::exit(3); }, Qt::QueuedConnection);
    }
    if (g_prevHandler) g_prevHandler(type, ctx, msg);
}

void chooseGraphicsApi() {
    QString g = qEnvironmentVariable("DESKTOP_PET_GRAPHICS").toLower();
#ifdef Q_OS_WIN
    // Software rendering: reliable per-pixel transparency (layered windows, so
    // clicks pass through transparent pixels) and the pet is a handful of pixels.
    if (g.isEmpty()) g = QStringLiteral("software");
#endif
    if (g == QLatin1String("software")) QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    else if (g == QLatin1String("opengl")) QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#ifdef Q_OS_WIN
    else if (g == QLatin1String("d3d11")) QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
#endif
}

} // namespace

int main(int argc, char *argv[]) {
    const bool clientMode = argc > 1 && argv[1][0] != '-';
    if (clientMode) {
        winnative::attachParentConsole();
        QCoreApplication app(argc, argv);
        return IpcClient::run(app.arguments().mid(1));
    }
    if (argc > 1 && (!std::strcmp(argv[1], "--help") || !std::strcmp(argv[1], "-h"))) {
        winnative::attachParentConsole();
        std::printf("DesktopPet: a tiny pixel pet for your desktop.\n\n"
                    "  DesktopPet                  start the pet (or show the running one)\n"
                    "  DesktopPet <method> [args]  feed | fetch | heal | wake | menu | status | ping | bubble <text>\n"
                    "                              on | off | toggle | quit | save | reload | newEgg | moveTo <x> <y>\n");
        return 0;
    }

    g_strict = qEnvironmentVariableIntValue("DESKTOP_PET_STRICT_QML") == 1;
    g_prevHandler = qInstallMessageHandler(messageHandler);

    chooseGraphicsApi();
    QQuickWindow::setDefaultAlphaBuffer(true);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("DesktopPet"));
    QApplication::setOrganizationName(QStringLiteral("desktop-pet"));
    QApplication::setApplicationVersion(QStringLiteral(DESKTOP_PET_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);

    // single instance: a second launch just brings the pet back
    QJsonObject reply;
    if (IpcClient::call(ipcServerName(), QStringLiteral("on"), {}, &reply, 1500)) return 0;

    // First run on Windows or macOS: the optional brain uses the friend's own Claude Code quota,
    // so it starts OFF. PetCore merges this partial config with its defaults; the
    // right-click menu turns it on.
    {
        const QString cfgDir = QDir::homePath() + QStringLiteral("/.config/desktop-pet");
        const QString cfgPath = cfgDir + QStringLiteral("/config.json");
        if (!QFile::exists(cfgPath) && QDir().mkpath(cfgDir)) {
            QFile f(cfgPath);
            if (f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) f.write("{\n  \"brain\": false\n}\n");
        }
    }

    QuickshellCompat::registerTypes();
    PetApp petApp;
    QString err;
    if (!petApp.startIpc(&err)) qWarning().noquote() << "desktop-pet: IPC server failed:" << err;
    petApp.setupTray();

    QQmlApplicationEngine engine;
    QuickshellCompat::installImageProvider(&engine);
#ifdef Q_OS_MACOS
    const QString hostQml = QStringLiteral(":/pet/MacHost.qml");
#else
    const QString hostQml = QStringLiteral(":/pet/WindowsHost.qml");
#endif
    engine.rootContext()->setContextProperty(QStringLiteral("petHostUrl"),
                                             QFile::exists(hostQml) ? QStringLiteral("qrc") + hostQml : QString());
    engine.rootContext()->setContextProperty(QStringLiteral("petPluginDir"), QCoreApplication::applicationDirPath());
    engine.load(QUrl(QStringLiteral("qrc:/pet/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 2;
    return app.exec();
}
