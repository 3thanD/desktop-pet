// QML module `Quickshell.Wayland` (compat subset): the WlrLayershell attached
// object and the WlrLayer / WlrKeyboardFocus enums. On Windows the layer maps to
// stacking (Overlay is raised above Top; both are always on top) and the
// keyboard focus to whether the window may take focus.
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqml.h>

class WlrLayer {
    Q_GADGET
public:
    enum Enum { Background = 0, Bottom = 1, Top = 2, Overlay = 3 };
    Q_ENUM(Enum)
};

class WlrKeyboardFocus {
    Q_GADGET
public:
    enum Enum { None = 0, Exclusive = 1, OnDemand = 2 };
    Q_ENUM(Enum)
};

class WlrLayershell : public QObject {
    Q_OBJECT
    // `namespace` is a C++ keyword but a valid property name for moc/QML.
    Q_PROPERTY(QString namespace READ ns WRITE setNs NOTIFY namespaceChanged)
    Q_PROPERTY(int layer READ layer WRITE setLayer NOTIFY layerChanged)
    Q_PROPERTY(int keyboardFocus READ keyboardFocus WRITE setKeyboardFocus NOTIFY keyboardFocusChanged)
    QML_ATTACHED(WlrLayershell)
public:
    explicit WlrLayershell(QObject *parent = nullptr) : QObject(parent) {}
    static WlrLayershell *qmlAttachedProperties(QObject *object) { return new WlrLayershell(object); }

    QString ns() const { return m_ns; }
    void setNs(const QString &n) { if (n != m_ns) { m_ns = n; emit namespaceChanged(); } }
    int layer() const { return m_layer; }
    void setLayer(int l) { if (l != m_layer) { m_layer = l; emit layerChanged(); } }
    int keyboardFocus() const { return m_focus; }
    void setKeyboardFocus(int f) { if (f != m_focus) { m_focus = f; emit keyboardFocusChanged(); } }

signals:
    void namespaceChanged();
    void layerChanged();
    void keyboardFocusChanged();

private:
    QString m_ns;
    int m_layer = WlrLayer::Top;
    int m_focus = WlrKeyboardFocus::None;
};
