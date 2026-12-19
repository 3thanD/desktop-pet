// Local IPC (docs/WINDOWS-PORT.md): QLocalServer named desktop-pet-<username>.
// Protocol: one JSON line {"method": "feed", "args": [], "target"?: "desktoppet"}
//        -> one JSON line {"result": "ok"} or {"error": "..."}.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <functional>

class QLocalServer;
class QLocalSocket;

QString ipcServerName();   // $DESKTOP_PET_IPC_NAME or desktop-pet-<username>

class IpcServer : public QObject {
    Q_OBJECT
public:
    // (method, args, target) -> {"result": ...} or {"error": ...}
    using Handler = std::function<QJsonObject(const QString &, const QStringList &, const QString &)>;
    explicit IpcServer(Handler handler, QObject *parent = nullptr);
    bool listen(const QString &name, QString *error = nullptr);
    QString serverName() const;

private:
    void onConnection();
    void onReadyRead(QLocalSocket *s);
    Handler m_handler;
    QLocalServer *m_server;
};

namespace IpcClient {
// Sends one request; returns false if no server answered within timeoutMs.
bool call(const QString &name, const QString &method, const QStringList &args, QJsonObject *reply,
          int timeoutMs = 3000);
// Client mode: `DesktopPet <method> [args]`. Starts the app when it is not running
// (except for status/ping/off/hide/quit). Prints the result; returns the exit code.
int run(const QStringList &args);
}
