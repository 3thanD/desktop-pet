// Central state shared by the Quickshell compat types and the app:
//  - where pet-helper lives, HOME / XDG_RUNTIME_DIR mapping
//  - "hide every pet window" flags (tray hide / `desktop-pet off`, full-screen app)
//  - notifications (notify-send rewrite) and the pet-off request
//  - IPC registry: IpcHandler targets and their QML functions
#pragma once

#include <QObject>
#include <QPointer>
#include <QHash>
#include <QList>
#include <QStringList>

class PanelWindow;

class CompatHost : public QObject {
    Q_OBJECT
public:
    static CompatHost *instance();

    // ---- paths
    // pet-helper executable: $DESKTOP_PET_HELPER, else <appdir>/pet-helper(.exe).
    // Empty when not found.
    QString helperPath() const;
    // Value returned by Quickshell.env(name). HOME -> QDir::homePath() on Windows,
    // XDG_RUNTIME_DIR -> %LOCALAPPDATA%/desktop-pet/run on Windows.
    QVariant env(const QString &name) const;
    static QString homeDir();
    static QString runtimeDir();

    // ---- visibility of all pet windows
    bool userHidden() const { return m_userHidden; }
    bool fullscreenHidden() const { return m_fullscreenHidden; }
    bool windowsHidden() const { return m_userHidden || m_fullscreenHidden; }
    void setUserHidden(bool h);
    void setFullscreenHidden(bool h);

    // ---- windows
    void registerWindow(PanelWindow *w);
    void unregisterWindow(PanelWindow *w);
    QList<PanelWindow *> windows() const;
    // QScreen::name() of the main pet window ("desktop-pet" namespace); "" if unknown.
    QString petScreenName() const;

    // ---- requests coming from rewritten processes
    void requestNotify(const QString &title, const QString &body) { emit notifyRequested(title, body); }
    void requestPetOff() { emit petOffRequested(); }

    // ---- IPC
    void registerIpc(const QString &target, QObject *handler);
    void unregisterIpc(const QString &target, QObject *handler);
    QStringList ipcTargets() const;
    bool hasIpcTarget(const QString &target) const;
    // Calls a QML function declared in an IpcHandler. Arguments are strings
    // (converted to the declared parameter types). Returns false + error on failure.
    bool invokeIpc(const QString &target, const QString &method, const QStringList &args,
                   QString *result, QString *error);

signals:
    void hiddenChanged();
    void notifyRequested(const QString &title, const QString &body);
    void petOffRequested();
    void ipcTargetsChanged();
    void windowsChanged();

private:
    explicit CompatHost(QObject *parent = nullptr);
    bool m_userHidden = false;
    bool m_fullscreenHidden = false;
    QList<QPointer<PanelWindow>> m_windows;
    QHash<QString, QPointer<QObject>> m_ipc;
};
