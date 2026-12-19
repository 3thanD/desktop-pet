#include "procrun.h"
#include <QProcess>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace petterm {

RunResult runProgram(const QString &program, const QStringList &args,
                     const QProcessEnvironment &env, int timeoutMs)
{
    RunResult r;
    QProcess p;
    p.setProcessEnvironment(env);
    p.setProcessChannelMode(QProcess::SeparateChannels);
    p.setStandardInputFile(QProcess::nullDevice());
#ifdef Q_OS_WIN
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= CREATE_NO_WINDOW;
    });
#endif
    p.start(program, args, QIODevice::ReadOnly);
    if (!p.waitForStarted(timeoutMs))
        return r;
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(1000);
        return r;
    }
    r.out = p.readAllStandardOutput();
    r.code = (p.exitStatus() == QProcess::NormalExit) ? p.exitCode() : -1;
    return r;
}

} // namespace petterm
