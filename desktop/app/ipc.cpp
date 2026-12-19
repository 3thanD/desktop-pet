#include "ipc.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QRegularExpression>
#include <QThread>

#include <cstdio>

QString ipcServerName() {
    const QString forced = qEnvironmentVariable("DESKTOP_PET_IPC_NAME");
    if (!forced.isEmpty()) return forced;
    QString user = qEnvironmentVariable("USERNAME");
    if (user.isEmpty()) user = qEnvironmentVariable("USER");
    if (user.isEmpty()) user = QStringLiteral("user");
    user.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
    return QStringLiteral("desktop-pet-") + user;
}

// ================================================================== server

IpcServer::IpcServer(Handler handler, QObject *parent)
    : QObject(parent), m_handler(std::move(handler)), m_server(new QLocalServer(this)) {
    // Only the current user may connect (named pipe ACL on Windows, 0700 socket on Unix).
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_server, &QLocalServer::newConnection, this, &IpcServer::onConnection);
}

bool IpcServer::listen(const QString &name, QString *error) {
    if (m_server->listen(name)) return true;
#ifndef Q_OS_WIN
    // stale socket file from a crashed instance (the caller checked nobody answers)
    if (m_server->serverError() == QAbstractSocket::AddressInUseError) {
        QLocalServer::removeServer(name);
        if (m_server->listen(name)) return true;
    }
#endif
    if (error) *error = m_server->errorString();
    return false;
}

QString IpcServer::serverName() const { return m_server->fullServerName(); }

void IpcServer::onConnection() {
    while (QLocalSocket *s = m_server->nextPendingConnection()) {
        connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        connect(s, &QLocalSocket::readyRead, this, [this, s] { onReadyRead(s); });
        if (s->bytesAvailable() > 0) onReadyRead(s);
    }
}

void IpcServer::onReadyRead(QLocalSocket *s) {
    while (s->canReadLine()) {
        const QByteArray line = s->readLine(64 * 1024).trimmed();
        if (line.isEmpty()) continue;
        QJsonObject reply;
        QJsonParseError perr{};
        const QJsonDocument doc = QJsonDocument::fromJson(line, &perr);
        if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
            reply.insert(QStringLiteral("error"), QStringLiteral("bad request"));
        } else {
            const QJsonObject req = doc.object();
            const QString method = req.value(QStringLiteral("method")).toString();
            QStringList args;
            for (const QJsonValue &v : req.value(QStringLiteral("args")).toArray())
                args << (v.isString() ? v.toString() : v.toVariant().toString());
            const QString target = req.value(QStringLiteral("target")).toString();
            if (method.isEmpty()) reply.insert(QStringLiteral("error"), QStringLiteral("missing method"));
            else reply = m_handler(method, args, target);
        }
        s->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
        s->flush();
    }
    if (s->bytesAvailable() > 64 * 1024) s->disconnectFromServer();   // no newline: refuse
}

// ================================================================== client

bool IpcClient::call(const QString &name, const QString &method, const QStringList &args, QJsonObject *reply,
                     int timeoutMs) {
    QLocalSocket sock;
    sock.connectToServer(name);
    if (!sock.waitForConnected(qMin(timeoutMs, 1000))) return false;
    QJsonObject req;
    req.insert(QStringLiteral("method"), method);
    req.insert(QStringLiteral("args"), QJsonArray::fromStringList(args));
    sock.write(QJsonDocument(req).toJson(QJsonDocument::Compact) + '\n');
    sock.flush();
    QDeadlineTimer deadline(timeoutMs);
    QByteArray buf;
    while (!buf.contains('\n')) {
        if (deadline.hasExpired()) return false;
        if (!sock.waitForReadyRead(int(qMax<qint64>(1, deadline.remainingTime())))) {
            if (sock.state() != QLocalSocket::ConnectedState) break;
            continue;
        }
        buf += sock.readAll();
    }
    const int nl = buf.indexOf('\n');
    if (nl < 0) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(buf.left(nl));
    if (!doc.isObject()) return false;
    if (reply) *reply = doc.object();
    sock.disconnectFromServer();
    return true;
}

int IpcClient::run(const QStringList &args) {
    const QString method = args.value(0);
    const QStringList rest = args.mid(1);
    const QString name = ipcServerName();
    static const QStringList noLaunch = {QStringLiteral("status"), QStringLiteral("ping"), QStringLiteral("off"),
                                         QStringLiteral("hide"), QStringLiteral("quit")};
    QJsonObject reply;
    bool ok = IpcClient::call(name, method, rest, &reply);
    bool launched = false;
    QDeadlineTimer deadline(15000);
    // not running yet, or the pet has not registered its IPC target yet
    while (!ok || reply.value(QStringLiteral("error")).toString() == QLatin1String("not-ready")) {
        if (!ok && !launched) {
            if (noLaunch.contains(method)) {
                std::fprintf(stderr, "Desktop Pet is not running\n");
                return 1;
            }
            QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
            launched = true;
        }
        if (deadline.hasExpired()) {
            std::fprintf(stderr, "Desktop Pet did not answer\n");
            return 1;
        }
        QThread::msleep(200);
        ok = IpcClient::call(name, method, rest, &reply);
    }
    if (reply.contains(QStringLiteral("error"))) {
        std::fprintf(stderr, "%s\n", reply.value(QStringLiteral("error")).toString().toUtf8().constData());
        return 1;
    }
    std::fprintf(stdout, "%s\n", reply.value(QStringLiteral("result")).toString().toUtf8().constData());
    std::fflush(stdout);
    return 0;
}
