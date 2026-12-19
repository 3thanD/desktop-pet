#include "io.h"
#include "compathost.h"
#include "log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QTimer>
#include <QSaveFile>
#include <QCursor>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>

#include <memory>

// ================================================================== Process

QsCompatProcess::QsCompatProcess(QObject *parent) : QObject(parent) {}

QsCompatProcess::~QsCompatProcess() {
    if (m_proc) {
        m_proc->disconnect(this);
        m_proc->kill();
        m_proc->waitForFinished(500);
        delete m_proc;
    }
}

void QsCompatProcess::componentComplete() {
    m_complete = true;
    if (m_startWanted) start();
}

void QsCompatProcess::setCommand(const QStringList &c) {
    if (c == m_command) return;
    m_command = c;
    emit commandChanged();
}

void QsCompatProcess::setWorkingDirectory(const QString &d) {
    if (d == m_workingDirectory) return;
    m_workingDirectory = d;
    emit workingDirectoryChanged();
}

void QsCompatProcess::setEnvironment(const QVariantMap &e) {
    if (e == m_environment) return;
    m_environment = e;
    emit environmentChanged();
}

qint64 QsCompatProcess::processId() const { return m_proc ? m_proc->processId() : 0; }

void QsCompatProcess::setRunning(bool r) {
    if (!m_complete) { m_startWanted = r; return; }
    if (r == m_running) return;
    if (r) start();
    else if (m_proc) m_proc->kill();   // finish() reports the exit
}

static bool isOption(const QString &a) { return a.startsWith(QLatin1Char('-')) && a.size() > 1; }

QsCompatProcess::Plan QsCompatProcess::plan(const QStringList &command) {
    Plan p;
    if (command.isEmpty()) { p.kind = Plan::Unsupported; return p; }
    const QString prog = command.first();
    const QString base = QFileInfo(prog).fileName();
    const QStringList rest = command.mid(1);

    // python3 -I <...>/helper.py ARGS -> pet-helper ARGS
    if (base == QLatin1String("python3") || base == QLatin1String("python")) {
        for (int i = 0; i < rest.size(); ++i) {
            if (isOption(rest.at(i))) continue;
            if (rest.at(i).endsWith(QLatin1String("helper.py"))) {
                const QString helper = CompatHost::instance()->helperPath();
                if (!helper.isEmpty()) {
                    p.kind = Plan::Exec;
                    p.program = helper;
                    p.args = rest.mid(i + 1);
                    return p;
                }
            }
            break;
        }
#ifdef Q_OS_WIN
        p.kind = Plan::Unsupported;   // never fall back to a system python on Windows
        return p;
#endif
    }

    if (base == QLatin1String("cp")) {
        QStringList paths;
        for (const QString &a : rest) if (!isOption(a)) paths << a;
        if (paths.size() == 2) { p.kind = Plan::Copy; p.args = paths; return p; }
        p.kind = Plan::Unsupported;
        return p;
    }

    if (base == QLatin1String("mkdir")) {
        QStringList paths;
        for (const QString &a : rest) if (!isOption(a)) paths << a;
        if (!paths.isEmpty()) { p.kind = Plan::Mkdir; p.args = paths; return p; }
        p.kind = Plan::Unsupported;
        return p;
    }

    if (base == QLatin1String("notify-send")) {
        // options that take a value
        static const QStringList withValue = {
            QStringLiteral("-a"), QStringLiteral("--app-name"), QStringLiteral("-u"), QStringLiteral("--urgency"),
            QStringLiteral("-t"), QStringLiteral("--expire-time"), QStringLiteral("-i"), QStringLiteral("--icon"),
            QStringLiteral("-c"), QStringLiteral("--category"), QStringLiteral("-h"), QStringLiteral("--hint"),
            QStringLiteral("-r"), QStringLiteral("--replace-id"), QStringLiteral("-A"), QStringLiteral("--action")};
        QStringList pos;
        for (int i = 0; i < rest.size(); ++i) {
            const QString &a = rest.at(i);
            if (withValue.contains(a)) { ++i; continue; }
            if (isOption(a)) continue;
            pos << a;
        }
        p.kind = Plan::Notify;
        p.args = {pos.value(0), pos.value(1)};
        return p;
    }

    if (base == QLatin1String("desktop-pet") || prog.endsWith(QLatin1String("/bin/desktop-pet"))) {
        if (rest.value(0) == QLatin1String("off")) { p.kind = Plan::PetOff; return p; }
        p.kind = Plan::Unsupported;
        return p;
    }

#ifdef Q_OS_WIN
    p.kind = Plan::Unsupported;
#else
    p.kind = Plan::Exec;
    p.program = prog;
    p.args = rest;
#endif
    return p;
}

StdioCollector *QsCompatProcess::collector(const char *name) const {
    // `stdout` / `stderr` are declared in Process.qml (see io.h)
    return qobject_cast<StdioCollector *>(property(name).value<QObject *>());
}

void QsCompatProcess::start() {
    if (m_running) return;
    const Plan p = plan(m_command);
    m_running = true;
    emit runningChanged();
    emit started();

    auto later = [this](int code) {
        QMetaObject::invokeMethod(this, [this, code] { finish(code, 0, QByteArray(), QByteArray()); },
                                  Qt::QueuedConnection);
    };

    switch (p.kind) {
    case Plan::Copy: {
        const QString src = p.args.at(0), dst = p.args.at(1);
        if (QFileInfo(dst).isDir()) {
            const QString target = QDir(dst).filePath(QFileInfo(src).fileName());
            QFile::remove(target);
            later(QFile::copy(src, target) ? 0 : 1);
        } else {
            if (QFileInfo::exists(dst)) QFile::remove(dst);
            later(QFile::copy(src, dst) ? 0 : 1);
        }
        return;
    }
    case Plan::Mkdir: {
        bool ok = true;
        for (const QString &d : p.args) ok = QDir().mkpath(d) && ok;
        later(ok ? 0 : 1);
        return;
    }
    case Plan::Notify:
        CompatHost::instance()->requestNotify(p.args.value(0), p.args.value(1));
        later(0);
        return;
    case Plan::PetOff:
        CompatHost::instance()->requestPetOff();
        later(0);
        return;
    case Plan::Unsupported:
        qCInfo(lcCompat) << "unsupported command, not run:" << m_command;
        later(127);
        return;
    case Plan::Exec:
        break;
    }

    auto *proc = new QProcess(this);
    m_proc = proc;
    m_isHelper = !p.program.isEmpty() && p.program == CompatHost::instance()->helperPath();
    proc->setProgram(p.program);
    proc->setArguments(p.args);
    if (!m_workingDirectory.isEmpty()) proc->setWorkingDirectory(m_workingDirectory);
    if (!m_environment.isEmpty()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (auto it = m_environment.cbegin(); it != m_environment.cend(); ++it) {
            if (it.value().isNull()) env.remove(it.key());
            else env.insert(it.key(), it.value().toString());
        }
        proc->setProcessEnvironment(env);
    }
#ifdef Q_OS_WIN
    // pet-helper is a console program: never flash a console window.
    proc->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= 0x08000000;   // CREATE_NO_WINDOW
    });
#endif
    auto out = std::make_shared<QByteArray>();
    auto err = std::make_shared<QByteArray>();
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc, out] {
        out->append(proc->readAllStandardOutput());
        if (StdioCollector *c = collector("stdout"); c && !c->waitForEnd()) c->setText(QString::fromUtf8(*out));
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc, err] {
        err->append(proc->readAllStandardError());
        if (StdioCollector *c = collector("stderr"); c && !c->waitForEnd()) c->setText(QString::fromUtf8(*err));
    });
    connect(proc, &QProcess::finished, this, [this, proc, out, err](int code, QProcess::ExitStatus st) {
        out->append(proc->readAllStandardOutput());
        err->append(proc->readAllStandardError());
        proc->deleteLater();
        finish(code, int(st), *out, *err);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        qCInfo(lcCompat) << "failed to start" << proc->program();
        proc->deleteLater();
        finish(127, 1, {}, {});
    });
    if (m_isHelper) {
        // A hung terminal (UI Automation) must not stall the pet: give up after 15 s.
        QTimer::singleShot(15000, proc, [proc] {
            if (proc->state() != QProcess::NotRunning) {
                qCInfo(lcCompat) << "pet-helper timed out, killing it";
                proc->kill();
            }
        });
    }
    proc->start();
}

void QsCompatProcess::finish(int code, int status, const QByteArray &out, const QByteArray &err) {
    if (!m_running) return;
    m_proc = nullptr;
    m_running = false;
    emit runningChanged();
    const QByteArray fixed = m_isHelper ? fixMonitorName(out) : out;
    m_isHelper = false;
    if (StdioCollector *c = collector("stdout")) { c->setText(QString::fromUtf8(fixed)); emit c->streamFinished(); }
    if (StdioCollector *c = collector("stderr")) { c->setText(QString::fromUtf8(err)); emit c->streamFinished(); }
    emit exited(code, status);
}

QByteArray QsCompatProcess::fixMonitorName(const QByteArray &json) {
    QJsonParseError err{};
    QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return json;
    QJsonObject o = doc.object();
    const QString name = o.value(QStringLiteral("monitor")).toString();
    if (name.isEmpty()) return json;
    const auto screens = QGuiApplication::screens();
    for (QScreen *s : screens)
        if (s->name() == name) return json;
    QScreen *pick = nullptr;
    const QJsonObject g = o.value(QStringLiteral("monitorGeom")).toObject();
    if (!g.isEmpty()) {
        const QRect r(g.value(QStringLiteral("x")).toInt(), g.value(QStringLiteral("y")).toInt(),
                      qMax(1, g.value(QStringLiteral("w")).toInt()), qMax(1, g.value(QStringLiteral("h")).toInt()));
        for (QScreen *s : screens)
            if (s->geometry().contains(r.center())) { pick = s; break; }
    }
    if (!pick) pick = QGuiApplication::screenAt(QCursor::pos());
    if (!pick) pick = QGuiApplication::primaryScreen();
    if (!pick) return json;
    qCInfo(lcCompat) << "helper monitor" << name << "-> screen" << pick->name();
    o.insert(QStringLiteral("monitor"), pick->name());
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

void QsCompatProcess::startDetached() {
    const Plan p = plan(m_command);
    if (p.kind == Plan::Exec) QProcess::startDetached(p.program, p.args, m_workingDirectory);
}

// ================================================================== FileView

FileView::FileView(QObject *parent) : QObject(parent) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(120);
    connect(&m_debounce, &QTimer::timeout, this, &FileView::onWatchEvent);
}

void FileView::componentComplete() {
    m_complete = true;
    rewatch();
    if (m_path.isEmpty()) return;
    if (m_blockLoading) doLoad(); else scheduleLoad();
}

void FileView::setPath(const QString &p) {
    if (p == m_path) return;
    m_path = p;
    m_text.clear();
    m_hasText = false;
    m_loaded = false;
    m_haveLastWritten = false;
    emit pathChanged();
    if (!m_complete) return;
    rewatch();
    if (!m_path.isEmpty()) { if (m_blockLoading) doLoad(); else scheduleLoad(); }
}

void FileView::setWatchChanges(bool w) {
    if (w == m_watch) return;
    m_watch = w;
    emit watchChangesChanged();
    if (m_complete) rewatch();
}

void FileView::scheduleLoad() {
    if (m_loadPending) return;
    m_loadPending = true;
    QMetaObject::invokeMethod(this, [this] { m_loadPending = false; doLoad(); }, Qt::QueuedConnection);
}

void FileView::doLoad() {
    if (m_path.isEmpty()) return;
    QFile f(m_path);
    if (!f.exists()) {
        m_loaded = false;
        if (m_printErrors) qCInfo(lcCompat) << "FileView: no such file" << m_path;
        emit loadFailed(1);
        return;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        m_loaded = false;
        if (m_printErrors) qCInfo(lcCompat) << "FileView: cannot read" << m_path;
        emit loadFailed(2);
        return;
    }
    m_text = QString::fromUtf8(f.readAll());
    m_hasText = true;
    m_loaded = true;
    emit loaded();
}

void FileView::reload() {
    if (m_blockLoading) doLoad(); else scheduleLoad();
}

QString FileView::text() {
    if (!m_hasText && m_blockAllReads && !m_path.isEmpty()) doLoad();
    return m_text;
}

void FileView::setText(const QString &text) {
    m_text = text;
    m_hasText = true;
    if (m_path.isEmpty() || m_blockWrites) return;
    const QByteArray bytes = text.toUtf8();
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    bool ok = false;
    if (m_atomic) {
        QSaveFile f(m_path);
        f.setDirectWriteFallback(true);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(bytes);
            ok = f.commit();
        }
    } else {
        QFile f(m_path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) ok = f.write(bytes) == bytes.size();
    }
    m_lastWritten = bytes;
    m_haveLastWritten = true;
    if (ok) {
        m_loaded = true;
        emit saved();
    } else {
        if (m_printErrors) qCInfo(lcCompat) << "FileView: cannot write" << m_path;
        emit saveFailed(3);
    }
    if (m_watch) rewatch();
}

void FileView::rewatch() {
    if (m_watcher) {
        const QStringList files = m_watcher->files(), dirs = m_watcher->directories();
        if (!files.isEmpty()) m_watcher->removePaths(files);
        if (!dirs.isEmpty()) m_watcher->removePaths(dirs);
    }
    if (!m_watch || m_path.isEmpty()) return;
    if (!m_watcher) {
        m_watcher = new QFileSystemWatcher(this);
        connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
        connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    }
    const QFileInfo fi(m_path);
    if (fi.exists()) m_watcher->addPath(fi.absoluteFilePath());
    if (QFileInfo(fi.absolutePath()).isDir()) m_watcher->addPath(fi.absolutePath());
}

void FileView::onWatchEvent() {
    if (!m_watch || m_path.isEmpty()) return;
    // atomic replacements drop the file from the watcher: re-add it
    const QFileInfo fi(m_path);
    if (fi.exists() && m_watcher && !m_watcher->files().contains(fi.absoluteFilePath()))
        m_watcher->addPath(fi.absoluteFilePath());
    QFile f(m_path);
    if (!f.exists()) {
        if (m_hasText) emit fileChanged();
        return;
    }
    if (!f.open(QIODevice::ReadOnly)) return;
    const QByteArray now = f.readAll();
    if (m_haveLastWritten && now == m_lastWritten) return;   // our own write
    if (m_hasText && now == m_text.toUtf8()) return;         // nothing new (sibling file changed)
    emit fileChanged();
}

// ================================================================== IpcHandler

IpcHandler::~IpcHandler() { CompatHost::instance()->unregisterIpc(m_target, this); }

void IpcHandler::componentComplete() {
    m_complete = true;
    reRegister(QString());
}

void IpcHandler::setTarget(const QString &t) {
    if (t == m_target) return;
    const QString old = m_target;
    m_target = t;
    emit targetChanged();
    if (m_complete) reRegister(old);
}

void IpcHandler::setEnabled(bool e) {
    if (e == m_enabled) return;
    m_enabled = e;
    emit enabledChanged();
    if (m_complete) reRegister(m_target);
}

void IpcHandler::reRegister(const QString &oldTarget) {
    if (!oldTarget.isEmpty()) CompatHost::instance()->unregisterIpc(oldTarget, this);
    if (m_enabled && !m_target.isEmpty()) CompatHost::instance()->registerIpc(m_target, this);
}
