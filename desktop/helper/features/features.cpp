// Entry points declared in the frozen features.h. Each prints one JSON object.
#include "features.h"
#include "features_internal.h"

#include <QFile>
#include <cstdio>

int cmdDockInfo(const QStringList &)
{
    petfeat::out(petfeat::dockInfo());
    return 0;
}

int cmdDockSteal(const QStringList &args)
{
    petfeat::out(petfeat::dockSteal(args.value(0, QStringLiteral("move"))));
    return 0;
}

int cmdDockRestore(const QStringList &)
{
    petfeat::out(petfeat::dockRestore());
    return 0;
}

int cmdTalk(const QStringList &args)
{
    QString raw;
    if (!args.isEmpty()) {
        raw = args.at(0);
    } else {   // like helper.py: payload on stdin when not given as an argument
        QFile in;
        if (in.open(stdin, QIODevice::ReadOnly))
            raw = QString::fromUtf8(in.readAll());
    }
    petfeat::out(petfeat::talk(raw));
    return 0;
}
