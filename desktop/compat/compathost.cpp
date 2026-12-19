#include "compathost.h"
#include "quickshell.h"
#include "io.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJSValue>
#include <QMetaMethod>
#include <QStandardPaths>
#include <QVariant>

CompatHost::CompatHost(QObject *parent) : QObject(parent) {}

CompatHost *CompatHost::instance() {
    static CompatHost *host = new CompatHost(QCoreApplication::instance());
    return host;
}

QString CompatHost::helperPath() const {
    const QString env = qEnvironmentVariable("DESKTOP_PET_HELPER");
    if (!env.isEmpty()) return env;
#ifdef Q_OS_WIN
    const QString name = QStringLiteral("pet-helper.exe");
#else
    const QString name = QStringLiteral("pet-helper");
#endif
    const QString p = QDir(QCoreApplication::applicationDirPath()).filePath(name);
    if (QFileInfo(p).isExecutable()) return p;
    return QString();
}

QString CompatHost::homeDir() {
#ifdef Q_OS_WIN
    return QDir::homePath();
#else
    const QString h = qEnvironmentVariable("HOME");
    return h.isEmpty() ? QDir::homePath() : h;
#endif
}

QString CompatHost::runtimeDir() {
#ifdef Q_OS_WIN
    QString base = qEnvironmentVariable("LOCALAPPDATA");
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/AppData/Local");
    QString dir = QDir::fromNativeSeparators(base) + QStringLiteral("/desktop-pet/run");
    QDir().mkpath(dir);
    return dir;
#else
    return qEnvironmentVariable("XDG_RUNTIME_DIR");
#endif
}

QVariant CompatHost::env(const QString &name) const {
    if (name == QLatin1String("HOME")) return homeDir();
    if (name == QLatin1String("XDG_RUNTIME_DIR")) {
        const QString d = runtimeDir();
        return d.isEmpty() ? QVariant() : QVariant(d);
    }
    if (!qEnvironmentVariableIsSet(name.toLocal8Bit().constData())) return QVariant();
    return qEnvironmentVariable(name.toLocal8Bit().constData());
}

void CompatHost::setUserHidden(bool h) {
    if (h == m_userHidden) return;
    m_userHidden = h;
    emit hiddenChanged();
}

void CompatHost::setFullscreenHidden(bool h) {
    if (h == m_fullscreenHidden) return;
    m_fullscreenHidden = h;
    emit hiddenChanged();
}

void CompatHost::registerWindow(PanelWindow *w) {
    if (!m_windows.contains(w)) m_windows.append(w);
    emit windowsChanged();
}

void CompatHost::unregisterWindow(PanelWindow *w) {
    m_windows.removeAll(w);
    m_windows.removeAll(nullptr);
    emit windowsChanged();
}

QList<PanelWindow *> CompatHost::windows() const {
    QList<PanelWindow *> out;
    for (const auto &w : m_windows)
        if (w) out.append(w);
    return out;
}

QString CompatHost::petScreenName() const {
    for (const auto &w : m_windows)
        if (w && w->layerNamespace() == QLatin1String("desktop-pet")) return w->screenName();
    return QString();
}

// ------------------------------------------------------------------ IPC

void CompatHost::registerIpc(const QString &target, QObject *handler) {
    if (target.isEmpty() || !handler) return;
    m_ipc.insert(target, handler);
    emit ipcTargetsChanged();
}

void CompatHost::unregisterIpc(const QString &target, QObject *handler) {
    auto it = m_ipc.find(target);
    if (it != m_ipc.end() && (it.value() == handler || it.value().isNull())) {
        m_ipc.erase(it);
        emit ipcTargetsChanged();
    }
}

QStringList CompatHost::ipcTargets() const {
    QStringList out;
    for (auto it = m_ipc.cbegin(); it != m_ipc.cend(); ++it)
        if (it.value()) out << it.key();
    out.sort();
    return out;
}

bool CompatHost::hasIpcTarget(const QString &target) const {
    auto it = m_ipc.constFind(target);
    return it != m_ipc.cend() && !it.value().isNull();
}

namespace {
QString variantToString(const QVariant &v) {
    if (!v.isValid()) return QString();
    if (v.metaType() == QMetaType::fromType<QJSValue>()) return v.value<QJSValue>().toString();
    if (v.canConvert<QString>()) return v.toString();
    return QString();
}
}

bool CompatHost::invokeIpc(const QString &target, const QString &method, const QStringList &args,
                           QString *result, QString *error) {
    auto it = m_ipc.constFind(target);
    if (it == m_ipc.cend() || it.value().isNull()) {
        if (error) *error = QStringLiteral("no such target: %1").arg(target);
        return false;
    }
    QObject *obj = it.value();
    const QMetaObject *mo = obj->metaObject();
    // Only functions declared in QML on top of the IpcHandler C++ type: never
    // deleteLater(), destroyed() and friends.
    const int firstOwn = IpcHandler::staticMetaObject.methodCount();
    int found = -1;
    bool nameMatched = false;
    for (int i = mo->methodCount() - 1; i >= firstOwn; --i) {
        const QMetaMethod m = mo->method(i);
        if (m.methodType() != QMetaMethod::Method && m.methodType() != QMetaMethod::Slot) continue;
        if (QString::fromLatin1(m.name()) != method) continue;
        nameMatched = true;
        if (m.parameterCount() == args.size()) { found = i; break; }
    }
    if (found < 0) {
        if (error)
            *error = nameMatched ? QStringLiteral("wrong number of arguments for %1").arg(method)
                                 : QStringLiteral("no such function: %1").arg(method);
        return false;
    }
    const QMetaMethod m = mo->method(found);

    QList<QVariant> storage;
    storage.reserve(args.size());
    QVector<void *> argv(args.size() + 1, nullptr);
    for (int i = 0; i < args.size(); ++i) {
        const QMetaType pt = m.parameterMetaType(i);
        QVariant v(args.at(i));
        if (pt.id() == QMetaType::QVariant || !pt.isValid()) {
            storage.append(v);
            argv[i + 1] = &storage.last();   // the QVariant itself
        } else {
            if (!v.convert(pt)) {
                if (error) *error = QStringLiteral("bad argument %1 for %2").arg(i + 1).arg(method);
                return false;
            }
            storage.append(v);
            argv[i + 1] = storage.last().data();
        }
    }

    const QMetaType rt = m.returnMetaType();
    QVariant ret;
    if (rt.id() == QMetaType::QVariant) {
        argv[0] = &ret;
    } else if (rt.isValid() && rt.id() != QMetaType::Void) {
        ret = QVariant(rt);
        argv[0] = ret.data();
    }
    QMetaObject::metacall(obj, QMetaObject::InvokeMetaMethod, found, argv.data());
    if (result) *result = variantToString(ret);
    return true;
}
