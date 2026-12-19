#include "fake_fixture.h"
#include <QFile>
#include <QHash>
#include <QJsonDocument>

QJsonObject loadFakeFixture(const QString &path)
{
    static QHash<QString, QJsonObject> cache;
    auto it = cache.constFind(path);
    if (it != cache.constEnd())
        return *it;
    QJsonObject obj;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        obj = QJsonDocument::fromJson(f.readAll()).object();
    cache.insert(path, obj);
    return obj;
}
