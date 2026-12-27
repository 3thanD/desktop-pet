// The app around PetCore: IPC server, system tray, full-screen avoidance,
// launch-at-login, and the compat hooks (notifications, `desktop-pet off`).
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

class IpcServer;
class QAction;
class QMenu;
class QProcess;
class QSystemTrayIcon;

class FullscreenWatcher : public QObject {
    Q_OBJECT
public:
    // source: "native" (Win32), "helper" (`pet-helper monitor` "fullscreen" field) or "off"
    explicit FullscreenWatcher(QObject *parent = nullptr);
    QString source() const { return m_source; }
    void start();
signals:
    void result(bool fullscreen, const QString &monitor);
private:
    void poll();
    QString m_source;
    QTimer m_timer;
    QPointer<QProcess> m_proc;
};

class PetApp : public QObject {
    Q_OBJECT
public:
    explicit PetApp(QObject *parent = nullptr);
    ~PetApp() override;
    bool startIpc(QString *error);
    void setupTray();
    QJsonObject handle(const QString &method, const QStringList &args, const QString &target);

    static bool autostartSupported();
    static bool autostartEnabled();
    static void setAutostart(bool on);

private:
    void setHidden(bool hidden);
    void callPet(const QString &method, const QStringList &args = {});
    void notify(const QString &title, const QString &body);
    void onFullscreen(bool fullscreen, const QString &monitor);
    void quit();
    void refreshTray();
    void setupColorMenu();
    void refreshColorMenu();
    void openColorPicker();

    IpcServer *m_ipc = nullptr;
    FullscreenWatcher *m_fullscreen = nullptr;
    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    QAction *m_toggleAction = nullptr;
    QAction *m_autostartAction = nullptr;
    QMenu *m_colorMenu = nullptr;
    QPointer<class QColorDialog> m_colorDialog;
    QTimer m_colorWrite;        // debounces live picker changes
    QString m_pendingColor;
    bool m_toldAboutTray = false;
};
