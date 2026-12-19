// pet-helper: native replacement for `python3 -I scripts/helper.py <cmd>` (see
// docs/WINDOWS-PORT.md). Prints exactly one compact JSON object plus "\n" on stdout.
//
//   scan [--prefer ADDR] | geom ADDR | monitor | cursor            (helper core, B)
//   dock-info | dock-steal MODE | dock-restore | talk JSON          (features, D)
#include "adapter.h"
#include "helper_core.h"
#include "terminals/terminal.h"
#include "features/features.h"
#include "fake/fake_terminal.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QStringList>
#include <cstdio>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

void petHelperInitProcess();   // win/dpi_awareness.cpp (no-op elsewhere)

static const char kUsage[] =
    "usage: pet-helper scan [--prefer ADDR] | geom ADDR | monitor | cursor |\n"
    "                  dock-info | dock-steal MODE | dock-restore | talk JSON\n";

static int out(const QJsonObject &obj)
{
    QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    bytes.append('\n');
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stdout);
    std::fflush(stdout);
    return 0;
}

static core::TerminalSet terminalSet()
{
    if (fakeTerminalsActive())
        return {fakeTerminalAdapters(), fakeKnownUnsupported()};
    return {terminalAdapters(), knownUnsupportedTerminals()};
}

int main(int argc, char **argv)
{
#ifdef Q_OS_WIN
    _setmode(_fileno(stdout), _O_BINARY);   // no CRLF translation
#endif
    petHelperInitProcess();
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    if (args.isEmpty()) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    const QString cmd = args.takeFirst();

    if (cmd == QLatin1String("dock-info"))
        return cmdDockInfo(args);
    if (cmd == QLatin1String("dock-steal"))
        return cmdDockSteal(args.isEmpty() ? QStringList{QStringLiteral("move")} : args);
    if (cmd == QLatin1String("dock-restore"))
        return cmdDockRestore(args);
    if (cmd == QLatin1String("talk")) {
        if (args.isEmpty()) {   // helper.py reads the payload from stdin then
            QFile in;
            in.open(stdin, QIODevice::ReadOnly);
            args << QString::fromUtf8(in.readAll());
        }
        return cmdTalk(args);
    }

    const bool known = cmd == QLatin1String("scan") || cmd == QLatin1String("monitor")
        || cmd == QLatin1String("cursor") || (cmd == QLatin1String("geom") && !args.isEmpty());
    if (!known) {
        std::fputs(kUsage, stderr);
        return 2;
    }

    std::unique_ptr<Compositor> comp = detectCompositor();
    if (!comp || !comp->available())
        return out(core::unsupportedCompositor());

    core::Rng rng = core::Rng::global();
    if (cmd == QLatin1String("scan")) {
        const QString prefer = (args.size() > 1 && args[0] == QLatin1String("--prefer")) ? args[1] : QString();
        return out(core::scan(*comp, terminalSet(), prefer, rng));
    }
    if (cmd == QLatin1String("geom"))
        return out(core::geom(*comp, args[0]));
    if (cmd == QLatin1String("cursor"))
        return out(core::cursor(*comp));
    return out(core::monitor(*comp));
}
