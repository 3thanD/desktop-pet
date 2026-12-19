// QML module `Quickshell.Io` (compat subset): Process (+ StdioCollector),
// FileView, IpcHandler.
//
// Process is a composite type (Process.qml) over QsCompatProcess so that the
// `stdout` / `stderr` properties live in QML: both names are C macros on MSVC,
// which must never reach moc.
#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQmlParserStatus>
#include <QStringList>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QtQml/qqml.h>

// ------------------------------------------------------------------ StdioCollector
class StdioCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(bool waitForEnd READ waitForEnd WRITE setWaitForEnd NOTIFY waitForEndChanged)
public:
    using QObject::QObject;
    QString text() const { return m_text; }
    void setText(const QString &t) { if (t != m_text) { m_text = t; emit textChanged(); } }
    bool waitForEnd() const { return m_waitForEnd; }
    void setWaitForEnd(bool w) { if (w != m_waitForEnd) { m_waitForEnd = w; emit waitForEndChanged(); } }
signals:
    void textChanged();
    void waitForEndChanged();
    void streamFinished();
private:
    QString m_text;
    bool m_waitForEnd = true;
};

// ------------------------------------------------------------------ Process
// Command rewriting (docs/WINDOWS-PORT.md):
//   python3 -I <...>/helper.py ARGS  -> <pet-helper> ARGS   (if pet-helper is found)
//   cp -f A B / mkdir -p D          -> native file operations
//   notify-send [-a APP] TITLE BODY -> CompatHost::notifyRequested (tray balloon)
//   <...>/bin/desktop-pet off       -> CompatHost::petOffRequested (hide the pet)
//   anything else                   -> run as-is on Linux; logged + exit 127 on Windows
class QsCompatProcess : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QStringList command READ command WRITE setCommand NOTIFY commandChanged)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(QString workingDirectory READ workingDirectory WRITE setWorkingDirectory NOTIFY workingDirectoryChanged)
    Q_PROPERTY(QVariantMap environment READ environment WRITE setEnvironment NOTIFY environmentChanged)
    Q_PROPERTY(qint64 processId READ processId NOTIFY runningChanged)
public:
    explicit QsCompatProcess(QObject *parent = nullptr);
    ~QsCompatProcess() override;
    void classBegin() override {}
    void componentComplete() override;

    QStringList command() const { return m_command; }
    void setCommand(const QStringList &c);
    bool running() const { return m_running; }
    void setRunning(bool r);
    QString workingDirectory() const { return m_workingDirectory; }
    void setWorkingDirectory(const QString &d);
    QVariantMap environment() const { return m_environment; }
    void setEnvironment(const QVariantMap &e);
    qint64 processId() const;

    Q_INVOKABLE void startDetached();

    // How a command would be executed; exposed for tests.
    struct Plan {
        enum Kind { Exec, Copy, Mkdir, Notify, PetOff, Unsupported } kind = Exec;
        QString program;
        QStringList args;
    };
    static Plan plan(const QStringList &command);
    // Helper JSON whose "monitor" is not a QScreen::name() gets the name of the
    // screen containing "monitorGeom" {x,y,w,h} (if given), else the screen under
    // the cursor, else the primary screen. Exposed for tests.
    static QByteArray fixMonitorName(const QByteArray &json);

signals:
    void commandChanged();
    void runningChanged();
    void workingDirectoryChanged();
    void environmentChanged();
    void started();
    void exited(int exitCode, int exitStatus);

private:
    void start();
    void finish(int code, int status, const QByteArray &out, const QByteArray &err);
    StdioCollector *collector(const char *name) const;

    QStringList m_command;
    bool m_running = false;
    bool m_complete = false;
    bool m_isHelper = false;
    bool m_startWanted = false;
    QString m_workingDirectory;
    QVariantMap m_environment;
    QPointer<QProcess> m_proc;
};

// ------------------------------------------------------------------ FileView
class FileView : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    Q_PROPERTY(bool watchChanges READ watchChanges WRITE setWatchChanges NOTIFY watchChangesChanged)
    Q_PROPERTY(bool printErrors READ printErrors WRITE setPrintErrors NOTIFY printErrorsChanged)
    Q_PROPERTY(bool atomicWrites READ atomicWrites WRITE setAtomicWrites NOTIFY atomicWritesChanged)
    Q_PROPERTY(bool blockLoading READ blockLoading WRITE setBlockLoading NOTIFY blockLoadingChanged)
    Q_PROPERTY(bool blockWrites READ blockWrites WRITE setBlockWrites NOTIFY blockWritesChanged)
    Q_PROPERTY(bool blockAllReads READ blockAllReads WRITE setBlockAllReads NOTIFY blockAllReadsChanged)
    Q_PROPERTY(bool preload READ preload WRITE setPreload NOTIFY preloadChanged)
public:
    explicit FileView(QObject *parent = nullptr);
    void classBegin() override {}
    void componentComplete() override;

    QString path() const { return m_path; }
    void setPath(const QString &p);
    bool watchChanges() const { return m_watch; }
    void setWatchChanges(bool w);
    bool printErrors() const { return m_printErrors; }
    void setPrintErrors(bool p) { if (p != m_printErrors) { m_printErrors = p; emit printErrorsChanged(); } }
    bool atomicWrites() const { return m_atomic; }
    void setAtomicWrites(bool a) { if (a != m_atomic) { m_atomic = a; emit atomicWritesChanged(); } }
    bool blockLoading() const { return m_blockLoading; }
    void setBlockLoading(bool b) { if (b != m_blockLoading) { m_blockLoading = b; emit blockLoadingChanged(); } }
    bool blockWrites() const { return m_blockWrites; }
    void setBlockWrites(bool b) { if (b != m_blockWrites) { m_blockWrites = b; emit blockWritesChanged(); } }
    bool blockAllReads() const { return m_blockAllReads; }
    void setBlockAllReads(bool b) { if (b != m_blockAllReads) { m_blockAllReads = b; emit blockAllReadsChanged(); } }
    bool preload() const { return m_preload; }
    void setPreload(bool p) { if (p != m_preload) { m_preload = p; emit preloadChanged(); } }
    bool isLoaded() const { return m_loaded; }

    Q_INVOKABLE QString text();
    Q_INVOKABLE void setText(const QString &text);
    Q_INVOKABLE void reload();
    Q_INVOKABLE bool waitForJob() { return true; }

signals:
    void pathChanged();
    void watchChangesChanged();
    void printErrorsChanged();
    void atomicWritesChanged();
    void blockLoadingChanged();
    void blockWritesChanged();
    void blockAllReadsChanged();
    void preloadChanged();
    void loaded();
    void loadFailed(int error);
    void fileChanged();
    void saved();
    void saveFailed(int error);

private:
    void scheduleLoad();
    void doLoad();
    void rewatch();
    void onWatchEvent();

    QString m_path;
    QString m_text;
    bool m_hasText = false;
    bool m_loaded = false;
    bool m_complete = false;
    bool m_watch = false;
    bool m_printErrors = true;
    bool m_atomic = true;
    bool m_blockLoading = false;
    bool m_blockWrites = false;
    bool m_blockAllReads = false;
    bool m_preload = true;
    bool m_loadPending = false;
    QByteArray m_lastWritten;
    bool m_haveLastWritten = false;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer m_debounce;
};

// ------------------------------------------------------------------ IpcHandler
// Registers its target with CompatHost; the app's IPC server (QLocalServer)
// calls the functions declared on the QML instance.
class IpcHandler : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString target READ target WRITE setTarget NOTIFY targetChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
public:
    explicit IpcHandler(QObject *parent = nullptr) : QObject(parent) {}
    ~IpcHandler() override;
    void classBegin() override {}
    void componentComplete() override;
    QString target() const { return m_target; }
    void setTarget(const QString &t);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool e);
signals:
    void targetChanged();
    void enabledChanged();
private:
    void reRegister(const QString &oldTarget);
    QString m_target;
    bool m_enabled = true;
    bool m_complete = false;
};
