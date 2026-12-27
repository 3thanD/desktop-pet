#include "quickshell.h"
#include "compathost.h"
#include "wayland.h"
#ifdef Q_OS_MACOS
#include "mac/mac_window.h"
#endif

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegion>
#include <QScreen>
#include <QUrl>

// ================================================================== ShellScreen

ShellScreen::ShellScreen(QScreen *s, QObject *parent) : QObject(parent), m_screen(s) {
    connect(s, &QScreen::geometryChanged, this, &ShellScreen::changed);
    connect(s, &QScreen::logicalDotsPerInchChanged, this, &ShellScreen::changed);
}
QString ShellScreen::name() const { return m_screen ? m_screen->name() : QString(); }
int ShellScreen::x() const { return m_screen ? m_screen->geometry().x() : 0; }
int ShellScreen::y() const { return m_screen ? m_screen->geometry().y() : 0; }
int ShellScreen::width() const { return m_screen ? m_screen->geometry().width() : 0; }
int ShellScreen::height() const { return m_screen ? m_screen->geometry().height() : 0; }
qreal ShellScreen::devicePixelRatio() const { return m_screen ? m_screen->devicePixelRatio() : 1.0; }

// ================================================================== Quickshell singleton

static QuickshellGlobal *g_quickshell = nullptr;

QuickshellGlobal::QuickshellGlobal(QObject *parent) : QObject(parent) {
    g_quickshell = this;
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &QuickshellGlobal::rebuild);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &QuickshellGlobal::rebuild);
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, &QuickshellGlobal::rebuild);
    rebuild();
}

QuickshellGlobal *QuickshellGlobal::instance() {
    if (!g_quickshell) new QuickshellGlobal(QCoreApplication::instance());
    return g_quickshell;
}

void QuickshellGlobal::rebuild() {
    QList<ShellScreen *> next;
    const auto screens = QGuiApplication::screens();
    for (QScreen *s : screens) {
        ShellScreen *found = nullptr;
        for (ShellScreen *w : std::as_const(m_list))
            if (w->screen() == s) found = w;
        next.append(found ? found : new ShellScreen(s, this));
    }
    for (ShellScreen *w : std::as_const(m_list))
        if (!next.contains(w)) w->deleteLater();
    m_list = next;
    emit screensChanged();
}

QList<QObject *> QuickshellGlobal::screens() const {
    QList<QObject *> out;
    for (ShellScreen *s : m_list) out.append(s);
    return out;
}

ShellScreen *QuickshellGlobal::wrap(QScreen *s) const {
    for (ShellScreen *w : m_list)
        if (w->screen() == s) return w;
    return nullptr;
}

ShellScreen *QuickshellGlobal::primary() const {
    ShellScreen *p = wrap(QGuiApplication::primaryScreen());
    return p ? p : (m_list.isEmpty() ? nullptr : m_list.first());
}

QVariant QuickshellGlobal::env(const QString &name) const { return CompatHost::instance()->env(name); }

static QString iconUrl(const QString &key, const QString &fallback = QString()) {
    QString url = QStringLiteral("image://qscompaticon/") + QString::fromLatin1(QUrl::toPercentEncoding(key));
    if (!fallback.isEmpty())
        url += QStringLiteral("?fallback=") + QString::fromLatin1(QUrl::toPercentEncoding(fallback));
    return url;
}

#ifdef Q_OS_WIN
// Pinned taskbar shortcuts: PetCore re-resolves a "stolen" icon by its id (name).
static QString pinnedTaskbarDir() {
    return QDir::fromNativeSeparators(qEnvironmentVariable("APPDATA")) +
           QStringLiteral("/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar");
}
#endif

QString QuickshellGlobal::iconPath(const QString &icon, const QString &fallback) const {
    if (icon.isEmpty()) return fallback.isEmpty() ? QString() : iconPath(fallback, QString());
    if (icon.startsWith(QLatin1String("file:")) || icon.startsWith(QLatin1String("qrc:")) ||
        icon.startsWith(QLatin1String("image:")))
        return icon;
    const QFileInfo fi(icon);
    if (fi.isAbsolute()) {
        // .lnk/.exe/... (rendered with the platform file icon) or an image file
        if (fi.exists()) return iconUrl(QDir::fromNativeSeparators(fi.absoluteFilePath()));
        return fallback.isEmpty() ? QString() : iconPath(fallback, QString());
    }
#ifdef Q_OS_WIN
    const QString lnk = pinnedTaskbarDir() + QLatin1Char('/') + icon + QStringLiteral(".lnk");
    if (QFileInfo::exists(lnk)) return iconUrl(lnk);
    if (!fallback.isEmpty() && fallback != icon) return iconPath(fallback, QString());
    return iconUrl(icon);
#elif defined(Q_OS_MACOS)
    // Apps by name: PetCore re-resolves a "stolen" Dock icon by its id.
    for (const QString &dir : {QStringLiteral("/Applications/"), QStringLiteral("/System/Applications/"),
                               QStringLiteral("/System/Applications/Utilities/"),
                               QDir::homePath() + QStringLiteral("/Applications/")}) {
        const QString app = dir + icon + QStringLiteral(".app");
        if (QFileInfo::exists(app)) return iconUrl(app);
    }
    if (!fallback.isEmpty() && fallback != icon) return iconPath(fallback, QString());
    return iconUrl(icon);
#else
    return iconUrl(icon, fallback);   // freedesktop theme lookup
#endif
}

QString QuickshellGlobal::iconPath(const QString &icon, bool check) const {
    if (check && !QFileInfo(icon).isAbsolute() && !QIcon::hasThemeIcon(icon)) return QString();
    return iconPath(icon, QString());
}

// ================================================================== Scope

QQmlListProperty<QObject> Scope::data() {
    return QQmlListProperty<QObject>(this, nullptr, &Scope::appendData, &Scope::countData, &Scope::atData,
                                     &Scope::clearData);
}
void Scope::appendData(QQmlListProperty<QObject> *p, QObject *o) {
    auto *self = static_cast<Scope *>(p->object);
    if (!o) return;
    if (!o->parent()) o->setParent(self);
    self->m_data.append(o);
}
qsizetype Scope::countData(QQmlListProperty<QObject> *p) { return static_cast<Scope *>(p->object)->m_data.size(); }
QObject *Scope::atData(QQmlListProperty<QObject> *p, qsizetype i) { return static_cast<Scope *>(p->object)->m_data.value(i); }
void Scope::clearData(QQmlListProperty<QObject> *p) { static_cast<Scope *>(p->object)->m_data.clear(); }

// ================================================================== SystemClock

SystemClock::SystemClock(QObject *parent) : QObject(parent) {
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &SystemClock::tick);
    tick();
}

void SystemClock::setEnabled(bool e) {
    if (e == m_enabled) return;
    m_enabled = e;
    emit enabledChanged();
    if (e) tick(); else m_timer.stop();
}

void SystemClock::setPrecision(int p) {
    if (p == m_precision) return;
    m_precision = p;
    emit precisionChanged();
    tick();
}

QDateTime SystemClock::truncated(const QDateTime &d) const {
    QTime t = d.time();
    if (m_precision == Hours) t = QTime(t.hour(), 0);
    else if (m_precision == Minutes) t = QTime(t.hour(), t.minute());
    else t = QTime(t.hour(), t.minute(), t.second());
    return QDateTime(d.date(), t);
}

void SystemClock::tick() {
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime t = truncated(now);
    if (t != m_date) { m_date = t; emit dateChanged(); }
    if (!m_enabled) return;
    qint64 step = m_precision == Hours ? 3600000 : (m_precision == Minutes ? 60000 : 1000);
    qint64 next = t.toMSecsSinceEpoch() + step - now.toMSecsSinceEpoch();
    m_timer.start(int(qBound<qint64>(10, next + 5, step + 5)));
}

// ================================================================== Region

QQuickItem *Region::item() const { return m_item; }

void Region::setItem(QQuickItem *i) {
    if (i == m_item) return;
    for (const auto &c : std::as_const(m_itemConns)) disconnect(c);
    m_itemConns.clear();
    m_item = i;
    if (i) {
        m_itemConns << connect(i, &QQuickItem::xChanged, this, &Region::changed)
                    << connect(i, &QQuickItem::yChanged, this, &Region::changed)
                    << connect(i, &QQuickItem::widthChanged, this, &Region::changed)
                    << connect(i, &QQuickItem::heightChanged, this, &Region::changed)
                    << connect(i, &QQuickItem::parentChanged, this, &Region::changed)
                    << connect(i, &QQuickItem::visibleChanged, this, &Region::changed);
    }
    emit changed();
}

QRect Region::windowRect() const {
    QRect r;
    if (m_item && m_item->isVisible() && m_item->width() > 0 && m_item->height() > 0)
        r = m_item->mapRectToScene(QRectF(0, 0, m_item->width(), m_item->height())).toAlignedRect();
    if (m_rect.width() > 0 && m_rect.height() > 0) r = r.united(m_rect);
    return r;
}

// ================================================================== PanelWindow

PanelWindow::PanelWindow(QObject *parent)
    : QObject(parent), m_anchors(new PanelAnchors(this)), m_margins(new PanelMargins(this)) {
    m_window = new QQuickWindow();
    m_window->setObjectName(QStringLiteral("PanelWindow"));
    m_window->setColor(Qt::transparent);
    connect(m_anchors, &PanelAnchors::changed, this, &PanelWindow::scheduleUpdate);
    connect(m_margins, &PanelMargins::changed, this, &PanelWindow::scheduleUpdate);
    connect(m_window, &QWindow::widthChanged, this, [this] { emit widthChanged(); scheduleUpdate(); });
    connect(m_window, &QWindow::heightChanged, this, [this] { emit heightChanged(); scheduleUpdate(); });
    connect(CompatHost::instance(), &CompatHost::hiddenChanged, this, &PanelWindow::scheduleUpdate);
    connect(QuickshellGlobal::instance(), &QuickshellGlobal::screensChanged, this, &PanelWindow::scheduleUpdate);
    CompatHost::instance()->registerWindow(this);
#ifdef Q_OS_MACOS
    // macOS sends no mouse-move events to click-through windows, so the pointer is polled
    // while a window is on screen. It is one cheap call, 25 times a second.
    m_inputTimer.setInterval(40);
    connect(&m_inputTimer, &QTimer::timeout, this, [this] {
        macwindow::updateInput(m_window, m_inputRect, !m_mask);
    });
#endif
}

void PanelWindow::updateMacWindow() {
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() != QLatin1String("cocoa")) return;
    if (!m_window->isVisible()) {
        m_inputTimer.stop();
        return;
    }
    macwindow::configure(m_window, keyboardFocus() == WlrKeyboardFocus::None);
    macwindow::updateInput(m_window, m_inputRect, !m_mask);
    if (!m_inputTimer.isActive()) m_inputTimer.start();
#endif
}

PanelWindow::~PanelWindow() {
    CompatHost::instance()->unregisterWindow(this);
    delete m_window;
    m_window = nullptr;
}

QQmlListProperty<QObject> PanelWindow::data() {
    return QQmlListProperty<QObject>(this, nullptr, &PanelWindow::appendData, &PanelWindow::countData,
                                     &PanelWindow::atData, &PanelWindow::clearData);
}

void PanelWindow::appendData(QQmlListProperty<QObject> *p, QObject *o) {
    auto *self = static_cast<PanelWindow *>(p->object);
    if (!o) return;
    if (auto *item = qobject_cast<QQuickItem *>(o)) item->setParentItem(self->m_window->contentItem());
    if (!o->parent()) o->setParent(self);
    self->m_data.append(o);
}
qsizetype PanelWindow::countData(QQmlListProperty<QObject> *p) {
    return static_cast<PanelWindow *>(p->object)->m_data.size();
}
QObject *PanelWindow::atData(QQmlListProperty<QObject> *p, qsizetype i) {
    return static_cast<PanelWindow *>(p->object)->m_data.value(i);
}
void PanelWindow::clearData(QQmlListProperty<QObject> *p) { static_cast<PanelWindow *>(p->object)->m_data.clear(); }

void PanelWindow::componentComplete() {
    m_complete = true;
    if (WlrLayershell *ls = layershell()) {
        connect(ls, &WlrLayershell::keyboardFocusChanged, this, &PanelWindow::scheduleUpdate);
        connect(ls, &WlrLayershell::layerChanged, this, &PanelWindow::scheduleUpdate);
        if (!ls->ns().isEmpty()) m_window->setTitle(ls->ns());
    }
    applyState();
}

WlrLayershell *PanelWindow::layershell() const {
    return qobject_cast<WlrLayershell *>(qmlAttachedPropertiesObject<WlrLayershell>(this, false));
}

QString PanelWindow::layerNamespace() const {
    WlrLayershell *ls = layershell();
    return ls ? ls->ns() : QString();
}
int PanelWindow::layer() const {
    WlrLayershell *ls = layershell();
    return ls ? ls->layer() : int(WlrLayer::Top);
}
int PanelWindow::keyboardFocus() const {
    WlrLayershell *ls = layershell();
    return ls ? ls->keyboardFocus() : int(WlrKeyboardFocus::None);
}

void PanelWindow::setVisible(bool v) {
    if (v == m_visible) return;
    m_visible = v;
    emit visibleChanged();
    scheduleUpdate();
}

void PanelWindow::setScreen(QObject *s) {
    if (s == m_screen) return;
    if (m_connectedScreen) disconnect(m_connectedScreen, nullptr, this, nullptr);
    m_screen = s;
    m_connectedScreen = qobject_cast<ShellScreen *>(s);
    if (m_connectedScreen) connect(m_connectedScreen, &ShellScreen::changed, this, &PanelWindow::scheduleUpdate);
    emit screenChanged();
    scheduleUpdate();
}

void PanelWindow::setImplicitWidth(int w) {
    if (w == m_implicitWidth) return;
    m_implicitWidth = w;
    emit implicitWidthChanged();
    scheduleUpdate();
}
void PanelWindow::setImplicitHeight(int h) {
    if (h == m_implicitHeight) return;
    m_implicitHeight = h;
    emit implicitHeightChanged();
    scheduleUpdate();
}
int PanelWindow::width() const { return m_window ? m_window->width() : 0; }
int PanelWindow::height() const { return m_window ? m_window->height() : 0; }

void PanelWindow::setColor(const QColor &c) {
    if (c == m_color) return;
    m_color = c;
    emit colorChanged();
    updateColor();
}
void PanelWindow::setExclusionMode(int m) {
    if (m == m_exclusionMode) return;
    m_exclusionMode = m;
    emit exclusionModeChanged();
}
void PanelWindow::setExclusiveZone(int z) {
    if (z == m_exclusiveZone) return;
    m_exclusiveZone = z;
    emit exclusiveZoneChanged();
}
void PanelWindow::setAboveWindows(bool a) {
    if (a == m_aboveWindows) return;
    m_aboveWindows = a;
    emit aboveWindowsChanged();
    updateFlags();
}

void PanelWindow::setMask(Region *r) {
    if (r == m_mask) return;
    if (m_mask) disconnect(m_mask, nullptr, this, nullptr);
    m_mask = r;
    if (r) connect(r, &Region::changed, this, &PanelWindow::scheduleUpdate);
    emit maskChanged();
    scheduleUpdate();
}

QQuickItem *PanelWindow::contentItem() const { return m_window ? m_window->contentItem() : nullptr; }

QScreen *PanelWindow::targetScreen() const {
    if (auto *ss = qobject_cast<ShellScreen *>(m_screen.data()))
        if (ss->screen()) return ss->screen();
    if (auto *qs = qobject_cast<QScreen *>(m_screen.data())) return qs;
    return QGuiApplication::primaryScreen();
}

QString PanelWindow::screenName() const {
    QScreen *s = targetScreen();
    return s ? s->name() : QString();
}

bool PanelWindow::isShown() const { return m_window && m_window->isVisible(); }
bool PanelWindow::inputTransparent() const { return m_transparentForInput; }

void PanelWindow::scheduleUpdate() {
    if (!m_complete || m_updatePending) return;
    m_updatePending = true;
    // Coalesce the many property changes of one frame (margins + size + mask).
    QMetaObject::invokeMethod(this, [this] {
        m_updatePending = false;
        applyState();
    }, Qt::QueuedConnection);
}

void PanelWindow::updateGeometry() {
    QScreen *s = targetScreen();
    if (!s) return;
    const QRect sg = s->geometry();
    const auto &a = *m_anchors;
    const auto &m = *m_margins;
    int w = m_implicitWidth > 0 ? m_implicitWidth : 1;
    int h = m_implicitHeight > 0 ? m_implicitHeight : 1;
    if (a.m_left && a.m_right) w = qMax(1, sg.width() - m.m_left - m.m_right);
    if (a.m_top && a.m_bottom) h = qMax(1, sg.height() - m.m_top - m.m_bottom);
    int x, y;
    if (a.m_left) x = sg.x() + m.m_left;
    else if (a.m_right) x = sg.x() + sg.width() - w - m.m_right;
    else x = sg.x() + (sg.width() - w) / 2;
    if (a.m_top) y = sg.y() + m.m_top;
    else if (a.m_bottom) y = sg.y() + sg.height() - h - m.m_bottom;
    else y = sg.y() + (sg.height() - h) / 2;
    if (m_window->screen() != s) m_window->setScreen(s);
    const QRect target(x, y, w, h);
    if (m_window->geometry() != target) m_window->setGeometry(target);
}

void PanelWindow::updateMask() {
    bool transparent = false;
    QRect rect;
    if (m_mask) {
        rect = m_mask->windowRect();
        transparent = rect.isEmpty();
    }
    if (transparent != m_transparentForInput) {
        m_transparentForInput = transparent;
        updateFlags();
    }
    if (rect != m_inputRect) {
        m_inputRect = rect;
        // QWindow::setMask(empty) means "no mask"; full click-through is the flag above.
#ifndef Q_OS_MACOS
        m_window->setMask(rect.isEmpty() ? QRegion() : QRegion(rect));
#endif
        // (On macOS a mask would also clip the drawing; updateMacWindow() handles input.)
    }
    updateColor();
}

void PanelWindow::updateColor() {
    if (!m_window) return;
    QColor c = m_color;
#ifdef Q_OS_WIN
    // A window without a mask takes input everywhere on Wayland. On Windows a
    // per-pixel-alpha window lets clicks through fully transparent pixels, so
    // give it an invisible 1/255 alpha (the menu's click-outside catcher).
    if (!m_mask && c.alpha() == 0) c = QColor(0, 0, 0, 1);
#endif
    if (m_window->color() != c) m_window->setColor(c);
}

void PanelWindow::updateFlags() {
    Qt::WindowFlags f = Qt::FramelessWindowHint | Qt::Tool | Qt::NoDropShadowWindowHint;
    if (m_aboveWindows) f |= Qt::WindowStaysOnTopHint;
    if (keyboardFocus() == WlrKeyboardFocus::None) f |= Qt::WindowDoesNotAcceptFocus;
#ifndef Q_OS_MACOS   // updateMacWindow() switches click-through itself
    if (m_transparentForInput) f |= Qt::WindowTransparentForInput;
#endif
    if (m_window->flags() != f) {
        const bool wasVisible = m_window->isVisible();
        m_window->setFlags(f);
        // some platforms need a re-show for flag changes on mapped windows
        if (wasVisible && !m_window->isVisible()) m_window->show();
    }
}

void PanelWindow::applyState() {
    if (!m_complete || !m_window) return;
    const bool show = m_visible && !CompatHost::instance()->windowsHidden() && targetScreen();
    updateGeometry();
    updateMask();
    updateFlags();
    if (show) {
        const bool first = !m_window->isVisible();
        if (first) m_window->show();
        // Overlay (the menu) above Top (pet, ball, patches); re-raise on map.
        // (offscreen/minimal test platforms cannot raise and would warn)
        static const bool canRaise = QGuiApplication::platformName() != QLatin1String("offscreen") &&
                                     QGuiApplication::platformName() != QLatin1String("minimal");
        if (canRaise && (first || layer() == WlrLayer::Overlay)) m_window->raise();
        if (keyboardFocus() == WlrKeyboardFocus::Exclusive && !m_window->isActive()) m_window->requestActivate();
        else if (first && keyboardFocus() == WlrKeyboardFocus::OnDemand) m_window->requestActivate();
        if (first) emit windowShown();
    } else if (m_window->isVisible()) {
        m_window->hide();
    }
    updateMacWindow();
}
