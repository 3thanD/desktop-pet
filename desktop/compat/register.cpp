#include "register.h"
#include "compathost.h"
#include "io.h"
#include "log.h"
#include "quickshell.h"
#include "wayland.h"

#include <QAbstractFileIconProvider>
#include <QFileInfo>
#include <QFont>
#include <QImageReader>
#include <QIcon>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QUrl>
#include <QUrlQuery>

Q_LOGGING_CATEGORY(lcCompat, "desktoppet.compat")

namespace {

// image://qscompaticon/<name>?fallback=<name>: theme icons (Linux) or files.
class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override {
        QString name = id, fallback;
        const int q = id.indexOf(QLatin1Char('?'));
        if (q >= 0) {
            name = id.left(q);
            fallback = QUrlQuery(id.mid(q + 1)).queryItemValue(QStringLiteral("fallback"), QUrl::FullyDecoded);
        }
        name = QUrl::fromPercentEncoding(name.toUtf8());
        QIcon icon;
        const QFileInfo fi(name);
        if (fi.isAbsolute() && fi.exists()) {
            if (QImageReader::supportedImageFormats().contains(fi.suffix().toLower().toLatin1()))
                icon = QIcon(name);
            else
                icon = QAbstractFileIconProvider().icon(fi);   // .lnk / .exe: the shell's icon
        }
        if (icon.isNull()) icon = QIcon::fromTheme(name);
        if (icon.isNull() && !fallback.isEmpty()) icon = QIcon::fromTheme(fallback);
        const QSize s = requested.isValid() && !requested.isEmpty() ? requested : QSize(32, 32);
        if (size) *size = s;
        return icon.isNull() ? QPixmap() : icon.pixmap(s);
    }
};

constexpr const char *kEnumOnly = "enum holder";

} // namespace

void QuickshellCompat::registerTypes() {
    static bool done = false;
    if (done) return;
    done = true;

#ifdef Q_OS_MACOS
    // The shared QML falls back to the generic "monospace" family, which macOS doesn't
    // have: render it with Menlo instead of an arbitrary fallback font.
    QFont::insertSubstitution(QStringLiteral("monospace"), QStringLiteral("Menlo"));
#endif

    // ---- Quickshell
    const char *qs = "Quickshell";
    qmlRegisterSingletonInstance(qs, 1, 0, "Quickshell", QuickshellGlobal::instance());
    qmlRegisterUncreatableType<ShellScreen>(qs, 1, 0, "ShellScreen", QStringLiteral("provided by Quickshell.screens"));
    qmlRegisterType<Scope>(qs, 1, 0, "Scope");
    qmlRegisterType<ShellRoot>(qs, 1, 0, "ShellRoot");
    qmlRegisterType<SystemClock>(qs, 1, 0, "SystemClock");
    qmlRegisterType<Region>(qs, 1, 0, "Region");
    qmlRegisterType<PanelWindow>(qs, 1, 0, "PanelWindow");
    qmlRegisterUncreatableType<PanelAnchors>(qs, 1, 0, "PanelAnchors", QStringLiteral("grouped property"));
    qmlRegisterUncreatableType<PanelMargins>(qs, 1, 0, "PanelMargins", QStringLiteral("grouped property"));
    qmlRegisterUncreatableMetaObject(ExclusionMode::staticMetaObject, qs, 1, 0, "ExclusionMode",
                                     QString::fromLatin1(kEnumOnly));

    // ---- Quickshell.Wayland
    const char *wl = "Quickshell.Wayland";
    qmlRegisterUncreatableType<WlrLayershell>(wl, 1, 0, "WlrLayershell", QStringLiteral("attached only"));
    qmlRegisterUncreatableMetaObject(WlrLayer::staticMetaObject, wl, 1, 0, "WlrLayer", QString::fromLatin1(kEnumOnly));
    qmlRegisterUncreatableMetaObject(WlrKeyboardFocus::staticMetaObject, wl, 1, 0, "WlrKeyboardFocus",
                                     QString::fromLatin1(kEnumOnly));

    // ---- Quickshell.Io
    const char *io = "Quickshell.Io";
    qmlRegisterType<StdioCollector>(io, 1, 0, "StdioCollector");
    qmlRegisterType<QsCompatProcess>(io, 1, 0, "QsCompatProcess");
    qmlRegisterType(QUrl(QStringLiteral("qrc:/quickshell-compat/Process.qml")), io, 1, 0, "Process");
    qmlRegisterType<FileView>(io, 1, 0, "FileView");
    qmlRegisterType<IpcHandler>(io, 1, 0, "IpcHandler");

    CompatHost::instance();
}

void QuickshellCompat::installImageProvider(QQmlEngine *engine) {
    if (!engine->imageProvider(QStringLiteral("qscompaticon")))
        engine->addImageProvider(QStringLiteral("qscompaticon"), new IconProvider);
}
