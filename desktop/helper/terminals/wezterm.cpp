#include "wezterm.h"
#include "calibration.h"
#include "procrun.h"
#include "textgrid.h"
#include "wezterm_logic.h"
#include "winfo.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace petterm {

namespace {

QString exeName()
{
#ifdef Q_OS_WIN
    return QStringLiteral("wezterm.exe");
#else
    return QStringLiteral("wezterm");
#endif
}

bool isExe(const QString &p) { return !p.isEmpty() && QFileInfo(p).isFile(); }

WezConfig loadConfig(const QString &exeDir)
{
    const QStringList cands = wezConfigCandidates(QDir::homePath(), exeDir,
                                                  qEnvironmentVariable("WEZTERM_CONFIG_FILE"),
                                                  qEnvironmentVariable("XDG_CONFIG_HOME"));
    for (const QString &c : cands) {
        QFile f(c);
        if (f.open(QIODevice::ReadOnly))
            return parseWezConfig(QString::fromUtf8(f.readAll()));
    }
    return WezConfig();
}

} // namespace

bool WezTermAdapter::matches(const Window &w) const
{
    const QString a = w.app.toLower();
    return a == QLatin1String("wezterm-gui") || a == QLatin1String("wezterm")
        || a == QLatin1String("org.wezfurlong.wezterm");
}

int WezTermAdapter::priority(const Window &w) const
{
    return w.title.contains(QLatin1String("btop"), Qt::CaseInsensitive) ? 0 : 1;
}

QString WezTermAdapter::locateCli(qint64 pid)
{
    const QString env = qEnvironmentVariable("PET_WEZTERM");
    if (!env.isEmpty())
        return isExe(env) ? env : QString();
    // Same install as the running GUI (covers portable / scoop / winget installs).
    const QString dir = processExeDir(pid);
    if (!dir.isEmpty() && isExe(dir + QLatin1Char('/') + exeName()))
        return dir + QLatin1Char('/') + exeName();
    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("wezterm"));
    if (!onPath.isEmpty())
        return onPath;
#ifdef Q_OS_WIN
    const QStringList guesses = {
        qEnvironmentVariable("ProgramFiles") + QStringLiteral("/WezTerm/wezterm.exe"),
        qEnvironmentVariable("ProgramW6432") + QStringLiteral("/WezTerm/wezterm.exe"),
        qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Programs/WezTerm/wezterm.exe"),
        QDir::homePath() + QStringLiteral("/scoop/apps/wezterm/current/wezterm.exe"),
    };
    for (const QString &g : guesses)
        if (isExe(g))
            return g;
#elif defined(Q_OS_MACOS)
    // apps opened from Finder don't get the shell's PATH
    const QStringList guesses = {
        QStringLiteral("/Applications/WezTerm.app/Contents/MacOS/wezterm"),
        QDir::homePath() + QStringLiteral("/Applications/WezTerm.app/Contents/MacOS/wezterm"),
        QStringLiteral("/opt/homebrew/bin/wezterm"), QStringLiteral("/usr/local/bin/wezterm")};
    for (const QString &g : guesses)
        if (isExe(g))
            return g;
#endif
    return QString();
}

QString WezTermAdapter::runtimeDir()
{
    const QString env = qEnvironmentVariable("PET_WEZTERM_RUNTIME_DIR");
    if (!env.isEmpty())
        return env;
#ifdef Q_OS_WIN
    // config::RUNTIME_DIR on Windows: %USERPROFILE%\.local\share\wezterm
    return QDir::homePath() + QStringLiteral("/.local/share/wezterm");
#else
    const QString xdg = qEnvironmentVariable("XDG_RUNTIME_DIR");
    return (xdg.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/share") : xdg) + QStringLiteral("/wezterm");
#endif
}

std::variant<GridInfo, QString> WezTermAdapter::gridInfo(const Window &w, double scale) const
{
    const QString exe = locateCli(w.pid);
    if (exe.isEmpty())
        return QStringLiteral("no-remote-control");

    // Talk to the GUI process that owns this window. This also sidesteps wezterm's
    // Windows GUI discovery bug (wezterm#4456).
    // Every call passes --no-auto-start so a scan can never spawn wezterm-mux-server.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("WEZTERM_PANE"));
    const QString sock = runtimeDir() + QStringLiteral("/gui-sock-") + QString::number(w.pid);
    const bool haveSock = w.pid > 0 && QFileInfo::exists(sock);
    if (haveSock)
        env.insert(QStringLiteral("WEZTERM_UNIX_SOCKET"), QDir::toNativeSeparators(sock));

    const QStringList listArgs = {QStringLiteral("cli"), QStringLiteral("--no-auto-start"), QStringLiteral("list"), QStringLiteral("--format"), QStringLiteral("json")};
    RunResult r = runProgram(exe, listArgs, env);
    if (r.code != 0 && haveSock) {
        env.remove(QStringLiteral("WEZTERM_UNIX_SOCKET"));
        r = runProgram(exe, listArgs, env);
    }
    if (r.code != 0)
        return QStringLiteral("no-remote-control");
    bool ok = false;
    const QList<WezPane> panes = parseWezList(r.out, &ok);
    if (!ok || panes.isEmpty())
        return QStringLiteral("no-remote-control");

    const WezSelection sel = selectWezPane(panes, w.title, [&]() -> std::optional<int> {
        const RunResult c = runProgram(exe, {QStringLiteral("cli"), QStringLiteral("--no-auto-start"), QStringLiteral("list-clients"),
                                             QStringLiteral("--format"), QStringLiteral("json")}, env);
        return c.code == 0 ? parseFocusedPane(c.out) : std::nullopt;
    });
    if (!sel.ok)
        return sel.error.isEmpty() ? QStringLiteral("unsupported-layout") : sel.error;

    const WindowGeometry geo = windowGeometry(w, scale);
    if (!geo.ok)
        return QStringLiteral("unsupported-layout");

    WezGeomIn in;
    in.sel = sel;
    in.cfg = loadConfig(QFileInfo(exe).absolutePath());
    in.clientW = geo.client.w();
    in.clientH = geo.client.h();
    in.clientDx = geo.client.l - geo.frame.l;
    in.clientDy = geo.client.t - geo.frame.t;
    in.scale = geo.scale;
#ifdef Q_OS_WIN
    in.defaultFrameFontPt = 10;
#else
    in.defaultFrameFontPt = 12;
#endif
    GridInfo g = computeWezGrid(in).grid;
    applyCalibration(g, calibrationFor(name()));

    handles_.insert(w.id, Handle{exe, env, sel.pane.paneId});
    return g;
}

std::optional<QStringList> WezTermAdapter::readCells(const Window &w, const GridInfo &info) const
{
    const auto it = handles_.constFind(w.id);
    if (it == handles_.constEnd())
        return std::nullopt;
    const RunResult r = runProgram(it->exe, {QStringLiteral("cli"), QStringLiteral("--no-auto-start"), QStringLiteral("get-text"),
                                             QStringLiteral("--pane-id"), QString::number(it->paneId)}, it->env);
    if (r.code != 0)
        return std::nullopt;
    return toRows(QString::fromUtf8(r.out), info.rows, info.cols);
}

} // namespace petterm
