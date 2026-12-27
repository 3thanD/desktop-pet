#include "petapp.h"
#include "ipc.h"
#include "win_native.h"

#include "compathost.h"
#include "quickshell.h"
#include "io.h"
#ifdef Q_OS_MACOS
#include "mac/mac_compositor.h"
#endif

#include <QAction>
#include <QColorDialog>
#include <QJsonParseError>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonDocument>
#include <QMenu>
#include <QPainter>
#include <QProcess>
#include <QQuickWindow>
#include <QSettings>
#include <QSystemTrayIcon>

#ifdef Q_OS_MACOS
#define PET_TRAY "menu bar"
#else
#define PET_TRAY "tray"
#endif

static const char kTarget[] = "desktoppet";

// ================================================================== FullscreenWatcher

FullscreenWatcher::FullscreenWatcher(QObject *parent) : QObject(parent) {
    m_source = qEnvironmentVariable("DESKTOP_PET_FULLSCREEN");
    if (m_source.isEmpty()) {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
        m_source = QStringLiteral("native");
#else
        m_source = QStringLiteral("helper");
#endif
    }
    bool ok = false;
    int ms = qEnvironmentVariableIntValue("DESKTOP_PET_FULLSCREEN_MS", &ok);
    m_timer.setInterval(ok && ms > 0 ? ms : 2000);
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &FullscreenWatcher::poll);
}

void FullscreenWatcher::start() {
    if (m_source == QLatin1String("off")) return;
    m_timer.start();
}

void FullscreenWatcher::poll() {
    if (m_source == QLatin1String("native")) {
#ifdef Q_OS_MACOS
        const MacCompositor mac;
        const std::optional<Monitor> mon = mac.focusedMonitor();
        emit result(mac.foregroundFullscreen().value_or(false), mon ? mon->name : QString());
        return;
#endif
        void *pet = nullptr;
        for (PanelWindow *w : CompatHost::instance()->windows())
            if (w->layerNamespace() == QLatin1String("desktop-pet") && w->window() && w->window()->handle())
                pet = reinterpret_cast<void *>(w->window()->winId());
        // native compares monitors itself; "" = matches the pet's monitor
        emit result(winnative::foregroundFullscreen(pet), QString());
        return;
    }
    if (m_source != QLatin1String("helper") || m_proc) return;
    const QString helper = CompatHost::instance()->helperPath();
    if (helper.isEmpty()) return;
    auto *p = new QProcess(this);
    m_proc = p;
#ifdef Q_OS_WIN
    p->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= 0x08000000; });
#endif
    connect(p, &QProcess::finished, this, [this, p](int, QProcess::ExitStatus) {
        const QJsonObject o = QJsonDocument::fromJson(QsCompatProcess::fixMonitorName(p->readAllStandardOutput())).object();
        p->deleteLater();
        // older helpers have no "fullscreen" field: treat as not full screen
        if (o.value(QStringLiteral("ok")).toBool())
            emit result(o.value(QStringLiteral("fullscreen")).toBool(false), o.value(QStringLiteral("monitor")).toString());
    });
    connect(p, &QProcess::errorOccurred, this, [p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) p->deleteLater();
    });
    p->start(helper, {QStringLiteral("monitor")});
}

// ================================================================== tray icon art

static QIcon makeTrayIcon() {
    // a tiny slime, drawn from the same kind of character grid as Sprites.js
    static const char *rows[] = {
        "................", "................", "................", "................",
        "......oooo......", "....oobbbboo....", "...obbbbbbbbo...", "..obbhbbbbbbbo..",
        "..obhbebbbebbo..", ".obbbbebbbebbbo.", ".obbbbbbmbbbbbo.", ".obbbbbbbbbbbbo.",
        ".oBBBBBBBBBBBBo.", "..oooooooooooo..", "................", "................"};
    QIcon icon;
    for (int scale : {1, 2, 3, 4}) {
        QPixmap pm(16 * scale, 16 * scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                QColor c;
                switch (rows[y][x]) {
                case 'o': c = QColor(0x1a, 0x1b, 0x26); break;
                case 'b': c = QColor(0x9e, 0xce, 0x6a); break;
                case 'B': c = QColor(0x73, 0xa9, 0x42); break;
                case 'h': c = QColor(0xe0, 0xf5, 0xc8); break;
                case 'e': c = QColor(0x1a, 0x1b, 0x26); break;
                case 'm': c = QColor(0x41, 0x48, 0x68); break;
                default: continue;
                }
                p.fillRect(x * scale, y * scale, scale, scale, c);
            }
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

// ================================================================== PetApp

PetApp::PetApp(QObject *parent) : QObject(parent) {
    CompatHost *host = CompatHost::instance();
    connect(host, &CompatHost::notifyRequested, this, &PetApp::notify);
    connect(host, &CompatHost::petOffRequested, this, [this] {
        setHidden(true);
        if (!m_toldAboutTray) {
            m_toldAboutTray = true;
            notify(QStringLiteral("Desktop Pet"),
                   QStringLiteral("Your pet is napping. Use the slime icon in the " PET_TRAY " to bring it back."));
        }
    });
    connect(host, &CompatHost::hiddenChanged, this, &PetApp::refreshTray);

    m_fullscreen = new FullscreenWatcher(this);
    connect(m_fullscreen, &FullscreenWatcher::result, this, &PetApp::onFullscreen);
    m_fullscreen->start();
}

PetApp::~PetApp() {
    if (m_tray) m_tray->hide();
    delete m_menu;
}

bool PetApp::startIpc(QString *error) {
    m_ipc = new IpcServer([this](const QString &m, const QStringList &a, const QString &t) { return handle(m, a, t); },
                          this);
    return m_ipc->listen(ipcServerName(), error);
}

QJsonObject PetApp::handle(const QString &method, const QStringList &args, const QString &target) {
    QJsonObject r;
    auto ok = [&r](const QString &v = QStringLiteral("ok")) { r.insert(QStringLiteral("result"), v); return r; };
    CompatHost *host = CompatHost::instance();
    if (target.isEmpty()) {
        // app-level methods (the Linux CLI's on/off/toggle live in the plugin host)
        if (method == QLatin1String("on") || method == QLatin1String("show")) { setHidden(false); return ok(); }
        if (method == QLatin1String("off") || method == QLatin1String("hide")) { setHidden(true); return ok(); }
        if (method == QLatin1String("toggle")) { setHidden(!host->userHidden()); return ok(); }
        if (method == QLatin1String("visible")) return ok(host->windowsHidden() ? QStringLiteral("false") : QStringLiteral("true"));
        if (method == QLatin1String("quit")) {
            QMetaObject::invokeMethod(this, &PetApp::quit, Qt::QueuedConnection);
            return ok();
        }
        if (method == QLatin1String("targets")) return ok(host->ipcTargets().join(QLatin1Char(',')));
    }
    const QString t = target.isEmpty() ? QString::fromLatin1(kTarget) : target;
    if (!host->hasIpcTarget(t)) {
        r.insert(QStringLiteral("error"), QStringLiteral("not-ready"));
        return r;
    }
    QString result, error;
    if (!host->invokeIpc(t, method, args, &result, &error)) {
        r.insert(QStringLiteral("error"), error);
        return r;
    }
    return ok(result);
}

void PetApp::callPet(const QString &method, const QStringList &args) {
    QString result, error;
    CompatHost::instance()->invokeIpc(QString::fromLatin1(kTarget), method, args, &result, &error);
}

void PetApp::setHidden(bool hidden) {
    if (hidden) callPet(QStringLiteral("save"));
    CompatHost::instance()->setUserHidden(hidden);
}

void PetApp::onFullscreen(bool fullscreen, const QString &monitor) {
    const QString petScreen = CompatHost::instance()->petScreenName();
    const bool hide = fullscreen && (monitor.isEmpty() || petScreen.isEmpty() || monitor == petScreen);
    CompatHost::instance()->setFullscreenHidden(hide);
}

void PetApp::notify(const QString &title, const QString &body) {
    if (m_tray && m_tray->isVisible() && QSystemTrayIcon::supportsMessages())
        m_tray->showMessage(title, body, m_tray->icon(), 10000);
    else
        qInfo().noquote() << "[notification]" << title << "-" << body;
}

void PetApp::quit() {
    callPet(QStringLiteral("save"));
    QCoreApplication::quit();
}

// ---------------------------------------------------------------- pet color
// The pet's body color is the "color" key of config.json: "theme", "complement" or
// "#rrggbb" (the same values as `desktop-pet color`). PetCore watches the file, so
// writing it recolors the pet at once. Unknown keys are kept.

static QString configPath() {
    return QDir::homePath() + QStringLiteral("/.config/desktop-pet/config.json");
}

static QJsonObject readConfig() {
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly)) return {};
    QJsonParseError e;
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &e);
    return d.isObject() ? d.object() : QJsonObject();
}

static QString currentColorSetting() {
    const QString c = readConfig().value(QStringLiteral("color")).toString();
    return c.isEmpty() ? QStringLiteral("theme") : c;
}

static bool writeColorSetting(const QString &value) {
    QFile probe(configPath());
    if (probe.exists() && probe.open(QIODevice::ReadOnly)) {
        // never overwrite a file we can't parse (the user may be editing it)
        QJsonParseError e;
        const QByteArray raw = probe.readAll();
        if (!raw.trimmed().isEmpty() && !QJsonDocument::fromJson(raw, &e).isObject()) return false;
    }
    QJsonObject cfg = readConfig();
    if (cfg.value(QStringLiteral("color")).toString() == value) return true;
    cfg.insert(QStringLiteral("color"), value);
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    QSaveFile out(configPath());
    if (!out.open(QIODevice::WriteOnly)) return false;
    out.write(QJsonDocument(cfg).toJson(QJsonDocument::Indented));
    return out.commit();
}

static QIcon swatchIcon(const QColor &c) {
    QPixmap pm(32, 32);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c.darker(160), 1));
    p.setBrush(c);
    p.drawEllipse(QRectF(1.5, 1.5, 13, 13));
    return QIcon(pm);
}

namespace {
struct Swatch { const char *name; const char *hex; };
// Bright, friendly picks that read well on light and dark desktops.
constexpr Swatch kSwatches[] = {
    {"Pink", "#ff6fb5"},   {"Purple", "#a974ff"}, {"Blue", "#4f8dff"}, {"Teal", "#2ec4b6"},
    {"Green", "#5cd65c"},  {"Yellow", "#ffd23f"}, {"Orange", "#ff9b3d"}, {"Red", "#ff5252"},
};
}

void PetApp::setupColorMenu() {
    m_colorMenu = m_menu->addMenu(QStringLiteral("Pet color"));
    m_colorWrite.setSingleShot(true);
    m_colorWrite.setInterval(120);
    connect(&m_colorWrite, &QTimer::timeout, this, [this] { writeColorSetting(m_pendingColor); });
    connect(m_colorMenu, &QMenu::aboutToShow, this, &PetApp::refreshColorMenu);
    refreshColorMenu();
}

void PetApp::refreshColorMenu() {
    if (!m_colorMenu) return;
    m_colorMenu->clear();
    const QString cur = currentColorSetting().toLower();
    auto choice = [&](const QString &label, const QString &value, const QIcon &icon = QIcon()) {
        QAction *a = m_colorMenu->addAction(icon, label, this, [value] { writeColorSetting(value); });
        a->setCheckable(true);
        a->setChecked(cur == value.toLower());
    };
    m_colorMenu->addAction(QStringLiteral("Choose color…"), this, &PetApp::openColorPicker);
    m_colorMenu->addSeparator();
    for (const Swatch &s : kSwatches)
        choice(QString::fromLatin1(s.name), QString::fromLatin1(s.hex), swatchIcon(QColor(QString::fromLatin1(s.hex))));
    m_colorMenu->addSeparator();
    choice(QStringLiteral("Theme colors"), QStringLiteral("theme"));
    choice(QStringLiteral("Opposite colors"), QStringLiteral("complement"));
    if (QColor::isValidColorName(cur) && cur.startsWith(QLatin1Char('#'))) {
        bool known = false;
        for (const Swatch &s : kSwatches) known = known || cur == QLatin1String(s.hex);
        if (!known) choice(QStringLiteral("Custom ") + cur, cur, swatchIcon(QColor(cur)));
    }
}

void PetApp::openColorPicker() {
    setHidden(false);
    if (m_colorDialog) {   // already open: bring it forward
        m_colorDialog->raise();
        m_colorDialog->activateWindow();
        return;
    }
    const QString before = currentColorSetting();
    const QColor start = QColor::isValidColorName(before) ? QColor(before) : QColor(QStringLiteral("#7fd36b"));
    auto *dlg = new QColorDialog(start);
    m_colorDialog = dlg;
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(QStringLiteral("Pet color"));
    dlg->setOption(QColorDialog::NoButtons, false);
    // Live preview while dragging around the wheel; Cancel puts the old color back.
    connect(dlg, &QColorDialog::currentColorChanged, this, [this](const QColor &c) {
        if (!c.isValid()) return;
        m_pendingColor = c.name(QColor::HexRgb);
        m_colorWrite.start();
    });
    connect(dlg, &QColorDialog::colorSelected, this, [this](const QColor &c) {
        m_colorWrite.stop();
        if (c.isValid()) writeColorSetting(c.name(QColor::HexRgb));
    });
    connect(dlg, &QDialog::rejected, this, [this, before] {
        m_colorWrite.stop();
        writeColorSetting(before);
    });
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

// ---------------------------------------------------------------- tray

void PetApp::setupTray() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    m_menu = new QMenu();
    m_toggleAction = m_menu->addAction(QStringLiteral("Hide pet"), this, [this] {
        setHidden(!CompatHost::instance()->userHidden());
    });
    m_menu->addSeparator();
    m_menu->addAction(QStringLiteral("Feed"), this, [this] { setHidden(false); callPet(QStringLiteral("feed")); });
    m_menu->addAction(QStringLiteral("Throw ball"), this, [this] {
        setHidden(false);
        QString result, error;
        CompatHost::instance()->invokeIpc(QString::fromLatin1(kTarget), QStringLiteral("fetch"), {}, &result, &error);
        if (!result.isEmpty() && result != QLatin1String("ok")) notify(QStringLiteral("Desktop Pet"), result);
    });
    m_menu->addAction(QStringLiteral("Open menu"), this, [this] { setHidden(false); callPet(QStringLiteral("menu")); });
    setupColorMenu();
    if (autostartSupported()) {
        m_menu->addSeparator();
        m_autostartAction = m_menu->addAction(QStringLiteral("Launch at login"));
        m_autostartAction->setCheckable(true);
        m_autostartAction->setChecked(autostartEnabled());
        connect(m_autostartAction, &QAction::toggled, this, [](bool on) { setAutostart(on); });
    }
    m_menu->addSeparator();
    m_menu->addAction(QStringLiteral("Quit"), this, &PetApp::quit);

    m_tray = new QSystemTrayIcon(makeTrayIcon(), this);
    m_tray->setToolTip(QStringLiteral("Desktop Pet"));
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason why) {
#ifdef Q_OS_MACOS
        Q_UNUSED(why);   // a click opens the menu on a Mac; "Show pet" is in there
#else
        if (why == QSystemTrayIcon::Trigger || why == QSystemTrayIcon::DoubleClick) setHidden(false);
#endif
    });
    m_tray->show();
    refreshTray();
}

void PetApp::refreshTray() {
    if (m_toggleAction)
        m_toggleAction->setText(CompatHost::instance()->userHidden() ? QStringLiteral("Show pet")
                                                                     : QStringLiteral("Hide pet"));
}

// ---------------------------------------------------------------- launch at login

static const char kRunKey[] = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const char kRunValue[] = "DesktopPet";

#ifdef Q_OS_MACOS
static QString launchAgentPath() {
    return QDir::homePath() + QStringLiteral("/Library/LaunchAgents/io.github.3thand.desktop-pet.plist");
}
#endif

bool PetApp::autostartSupported() {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return true;
#else
    return false;
#endif
}

bool PetApp::autostartEnabled() {
#ifdef Q_OS_WIN
    QSettings reg(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    return reg.contains(QString::fromLatin1(kRunValue));
#elif defined(Q_OS_MACOS)
    return QFile::exists(launchAgentPath());
#else
    return false;
#endif
}

void PetApp::setAutostart(bool on) {
#ifdef Q_OS_WIN
    // Only ever written when the user ticks "Launch at login" in the tray menu.
    QSettings reg(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    if (on)
        reg.setValue(QString::fromLatin1(kRunValue),
                     QLatin1Char('"') + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) +
                         QLatin1Char('"'));
    else
        reg.remove(QString::fromLatin1(kRunValue));
#elif defined(Q_OS_MACOS)
    // Same rule: written only when the user ticks the box. launchd reads it at the next login.
    if (!on) {
        QFile::remove(launchAgentPath());
        return;
    }
    QDir().mkpath(QFileInfo(launchAgentPath()).absolutePath());
    QSaveFile f(launchAgentPath());
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QStringLiteral(
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                "<plist version=\"1.0\"><dict>\n"
                "  <key>Label</key><string>io.github.3thand.desktop-pet</string>\n"
                "  <key>ProgramArguments</key><array><string>%1</string></array>\n"
                "  <key>RunAtLoad</key><true/>\n"
                "  <key>ProcessType</key><string>Interactive</string>\n"
                "</dict></plist>\n")
                .arg(QCoreApplication::applicationFilePath().toHtmlEscaped())
                .toUtf8());
    f.commit();
#else
    Q_UNUSED(on);
#endif
}
