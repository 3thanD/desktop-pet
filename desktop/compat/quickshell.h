// QML module `Quickshell` (compat subset): Quickshell singleton, ShellScreen,
// ShellRoot, Scope, SystemClock, ExclusionMode, Region, PanelWindow.
#pragma once

#include <QObject>
#include <QColor>
#include <QDateTime>
#include <QPointer>
#include <QQmlListProperty>
#include <QQmlParserStatus>
#include <QRect>
#include <QTimer>
#include <QHash>
#include <QtQml/qqml.h>
#include <QScreen>
#include <QQuickItem>
class QQuickWindow;
class WlrLayershell;

// ------------------------------------------------------------------ ShellScreen
class ShellScreen : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(int x READ x NOTIFY changed)
    Q_PROPERTY(int y READ y NOTIFY changed)
    Q_PROPERTY(int width READ width NOTIFY changed)
    Q_PROPERTY(int height READ height NOTIFY changed)
    Q_PROPERTY(qreal devicePixelRatio READ devicePixelRatio NOTIFY changed)
public:
    explicit ShellScreen(QScreen *s, QObject *parent = nullptr);
    QScreen *screen() const { return m_screen; }
    QString name() const;
    int x() const;
    int y() const;
    int width() const;
    int height() const;
    qreal devicePixelRatio() const;
signals:
    void changed();
private:
    QPointer<QScreen> m_screen;
};

// ------------------------------------------------------------------ Quickshell singleton
class QuickshellGlobal : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<QObject *> screens READ screens NOTIFY screensChanged)
public:
    explicit QuickshellGlobal(QObject *parent = nullptr);
    static QuickshellGlobal *instance();
    QList<QObject *> screens() const;
    ShellScreen *wrap(QScreen *s) const;
    ShellScreen *primary() const;

    Q_INVOKABLE QVariant env(const QString &name) const;
    Q_INVOKABLE QString iconPath(const QString &icon) const { return iconPath(icon, QString()); }
    Q_INVOKABLE QString iconPath(const QString &icon, const QString &fallback) const;
    Q_INVOKABLE QString iconPath(const QString &icon, bool check) const;
signals:
    void screensChanged();
private:
    void rebuild();
    QList<ShellScreen *> m_list;
};

// ------------------------------------------------------------------ ShellRoot / Scope
class Scope : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlListProperty<QObject> data READ data)
    Q_CLASSINFO("DefaultProperty", "data")
public:
    explicit Scope(QObject *parent = nullptr) : QObject(parent) {}
    QQmlListProperty<QObject> data();
private:
    static void appendData(QQmlListProperty<QObject> *p, QObject *o);
    static qsizetype countData(QQmlListProperty<QObject> *p);
    static QObject *atData(QQmlListProperty<QObject> *p, qsizetype i);
    static void clearData(QQmlListProperty<QObject> *p);
    QList<QObject *> m_data;
};

class ShellRoot : public Scope {
    Q_OBJECT
public:
    explicit ShellRoot(QObject *parent = nullptr) : Scope(parent) {}
};

// ------------------------------------------------------------------ SystemClock
class SystemClock : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(int precision READ precision WRITE setPrecision NOTIFY precisionChanged)
    Q_PROPERTY(QDateTime date READ date NOTIFY dateChanged)
    Q_PROPERTY(int hours READ hours NOTIFY dateChanged)
    Q_PROPERTY(int minutes READ minutes NOTIFY dateChanged)
    Q_PROPERTY(int seconds READ seconds NOTIFY dateChanged)
public:
    enum Precision { Hours = 1, Minutes = 2, Seconds = 3 };
    Q_ENUM(Precision)
    explicit SystemClock(QObject *parent = nullptr);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool e);
    int precision() const { return m_precision; }
    void setPrecision(int p);
    QDateTime date() const { return m_date; }
    int hours() const { return m_date.time().hour(); }
    int minutes() const { return m_date.time().minute(); }
    int seconds() const { return m_date.time().second(); }
signals:
    void enabledChanged();
    void precisionChanged();
    void dateChanged();
private:
    void tick();
    QDateTime truncated(const QDateTime &d) const;
    bool m_enabled = true;
    int m_precision = Seconds;
    QDateTime m_date;
    QTimer m_timer;
};

// ------------------------------------------------------------------ enums
class ExclusionMode {
    Q_GADGET
public:
    enum Enum { Normal = 0, Ignore = 1, Auto = 2 };
    Q_ENUM(Enum)
};

// ------------------------------------------------------------------ Region
// Only what the pet uses: `Region {}` (no input anywhere) and
// `Region { item: x }` (input only on x). x/y/width/height add a plain rect.
class Region : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQuickItem *item READ item WRITE setItem NOTIFY changed)
    Q_PROPERTY(int x READ x WRITE setX NOTIFY changed)
    Q_PROPERTY(int y READ y WRITE setY NOTIFY changed)
    Q_PROPERTY(int width READ width WRITE setWidth NOTIFY changed)
    Q_PROPERTY(int height READ height WRITE setHeight NOTIFY changed)
public:
    explicit Region(QObject *parent = nullptr) : QObject(parent) {}
    QQuickItem *item() const;
    void setItem(QQuickItem *i);
    int x() const { return m_rect.x(); }
    int y() const { return m_rect.y(); }
    int width() const { return m_rect.width(); }
    int height() const { return m_rect.height(); }
    void setX(int v) { if (v != m_rect.x()) { m_rect.moveLeft(v); emit changed(); } }
    void setY(int v) { if (v != m_rect.y()) { m_rect.moveTop(v); emit changed(); } }
    void setWidth(int v) { if (v != m_rect.width()) { m_rect.setWidth(v); emit changed(); } }
    void setHeight(int v) { if (v != m_rect.height()) { m_rect.setHeight(v); emit changed(); } }
    // Input rectangle in window coordinates (empty = no input).
    QRect windowRect() const;
signals:
    void changed();
private:
    QPointer<QQuickItem> m_item;
    QRect m_rect;
    QList<QMetaObject::Connection> m_itemConns;
};

// ------------------------------------------------------------------ PanelWindow
class PanelAnchors : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool top MEMBER m_top NOTIFY changed)
    Q_PROPERTY(bool bottom MEMBER m_bottom NOTIFY changed)
    Q_PROPERTY(bool left MEMBER m_left NOTIFY changed)
    Q_PROPERTY(bool right MEMBER m_right NOTIFY changed)
public:
    using QObject::QObject;
    bool m_top = false, m_bottom = false, m_left = false, m_right = false;
signals:
    void changed();
};

class PanelMargins : public QObject {
    Q_OBJECT
    Q_PROPERTY(int top MEMBER m_top NOTIFY changed)
    Q_PROPERTY(int bottom MEMBER m_bottom NOTIFY changed)
    Q_PROPERTY(int left MEMBER m_left NOTIFY changed)
    Q_PROPERTY(int right MEMBER m_right NOTIFY changed)
public:
    using QObject::QObject;
    int m_top = 0, m_bottom = 0, m_left = 0, m_right = 0;
signals:
    void changed();
};

// A top-level frameless, transparent, always-on-top tool window. Children
// Items are parented to the window's content item (like Quickshell).
class PanelWindow : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QQmlListProperty<QObject> data READ data)
    Q_CLASSINFO("DefaultProperty", "data")
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(QObject *screen READ screen WRITE setScreen NOTIFY screenChanged)
    Q_PROPERTY(PanelAnchors *anchors READ anchors CONSTANT)
    Q_PROPERTY(PanelMargins *margins READ margins CONSTANT)
    Q_PROPERTY(int implicitWidth READ implicitWidth WRITE setImplicitWidth NOTIFY implicitWidthChanged)
    Q_PROPERTY(int implicitHeight READ implicitHeight WRITE setImplicitHeight NOTIFY implicitHeightChanged)
    Q_PROPERTY(int width READ width NOTIFY widthChanged)
    Q_PROPERTY(int height READ height NOTIFY heightChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(int exclusionMode READ exclusionMode WRITE setExclusionMode NOTIFY exclusionModeChanged)
    Q_PROPERTY(int exclusiveZone READ exclusiveZone WRITE setExclusiveZone NOTIFY exclusiveZoneChanged)
    Q_PROPERTY(Region *mask READ mask WRITE setMask NOTIFY maskChanged)
    Q_PROPERTY(QQuickItem *contentItem READ contentItem CONSTANT)
    Q_PROPERTY(bool aboveWindows READ aboveWindows WRITE setAboveWindows NOTIFY aboveWindowsChanged)
public:
    explicit PanelWindow(QObject *parent = nullptr);
    ~PanelWindow() override;

    void classBegin() override {}
    void componentComplete() override;

    QQmlListProperty<QObject> data();
    bool visible() const { return m_visible; }
    void setVisible(bool v);
    QObject *screen() const { return m_screen; }
    void setScreen(QObject *s);
    PanelAnchors *anchors() const { return m_anchors; }
    PanelMargins *margins() const { return m_margins; }
    int implicitWidth() const { return m_implicitWidth; }
    void setImplicitWidth(int w);
    int implicitHeight() const { return m_implicitHeight; }
    void setImplicitHeight(int h);
    int width() const;
    int height() const;
    QColor color() const { return m_color; }
    void setColor(const QColor &c);
    int exclusionMode() const { return m_exclusionMode; }
    void setExclusionMode(int m);
    int exclusiveZone() const { return m_exclusiveZone; }
    void setExclusiveZone(int z);
    Region *mask() const { return m_mask; }
    void setMask(Region *r);
    QQuickItem *contentItem() const;
    bool aboveWindows() const { return m_aboveWindows; }
    void setAboveWindows(bool a);

    QQuickWindow *window() const { return m_window; }
    // WlrLayershell attached values (or defaults)
    QString layerNamespace() const;
    int layer() const;
    int keyboardFocus() const;
    QString screenName() const;
    bool isShown() const;
    // Effective input rect (window coords); for tests.
    bool inputTransparent() const;
    QRect inputRect() const { return m_inputRect; }

signals:
    void visibleChanged();
    void screenChanged();
    void implicitWidthChanged();
    void implicitHeightChanged();
    void widthChanged();
    void heightChanged();
    void colorChanged();
    void exclusionModeChanged();
    void exclusiveZoneChanged();
    void maskChanged();
    void aboveWindowsChanged();
    void windowShown();

private:
    void scheduleUpdate();
    void applyState();
    void updateGeometry();
    void updateMask();
    void updateFlags();
    void updateColor();
    void updateMacWindow();   // no-op except on macOS
    QScreen *targetScreen() const;
    WlrLayershell *layershell() const;

    static void appendData(QQmlListProperty<QObject> *p, QObject *o);
    static qsizetype countData(QQmlListProperty<QObject> *p);
    static QObject *atData(QQmlListProperty<QObject> *p, qsizetype i);
    static void clearData(QQmlListProperty<QObject> *p);

    QQuickWindow *m_window = nullptr;
    QList<QObject *> m_data;
    bool m_complete = false;
    bool m_visible = true;
    QPointer<QObject> m_screen;
    QPointer<ShellScreen> m_connectedScreen;
    PanelAnchors *m_anchors;
    PanelMargins *m_margins;
    int m_implicitWidth = 0;
    int m_implicitHeight = 0;
    QColor m_color = QColor(Qt::white);
    int m_exclusionMode = ExclusionMode::Normal;
    int m_exclusiveZone = 0;
    QPointer<Region> m_mask;
    bool m_aboveWindows = true;
    bool m_transparentForInput = false;
    QRect m_inputRect;
    bool m_updatePending = false;
    bool m_wasShown = false;
#ifdef Q_OS_MACOS
    QTimer m_inputTimer;   // see updateMacWindow()
#endif
};
