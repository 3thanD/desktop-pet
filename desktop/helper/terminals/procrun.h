// Run a CLI with a timeout and capture stdout. On Windows the child gets
// CREATE_NO_WINDOW so no console window flashes while the pet scans.
#pragma once
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace petterm {

struct RunResult { int code = -1; QByteArray out; };

RunResult runProgram(const QString &program, const QStringList &args,
                     const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment(),
                     int timeoutMs = 2500);

} // namespace petterm
