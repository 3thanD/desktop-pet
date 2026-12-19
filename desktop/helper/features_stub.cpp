// Fallback used only when desktop/helper/features/ provides no implementation yet
// (agent D owns the real one). Same JSON shapes as scripts/helper.py, doing nothing.
#include "features/features.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <cstdio>

static int printJson(const QJsonObject &o)
{
    QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact);
    b.append('\n');
    std::fwrite(b.constData(), 1, size_t(b.size()), stdout);
    std::fflush(stdout);
    return 0;
}

int cmdDockInfo(const QStringList &)
{
    return printJson({{"ok", true}, {"installed", false}, {"running", false}, {"heist", false},
                 {"pinned", QJsonArray()}});
}
int cmdDockSteal(const QStringList &)
{
    return printJson({{"ok", true}, {"applied", false}, {"reason", "dock not installed"},
                 {"id", "explorer"}, {"icon", "explorer"}});
}
int cmdDockRestore(const QStringList &)
{
    return printJson({{"ok", true}, {"restored", false}, {"restarted", false}});
}
int cmdTalk(const QStringList &)
{
    return printJson({{"text", "*wiggles*"}, {"source", "canned"}});
}
