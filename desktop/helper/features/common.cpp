#include "features_internal.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <cstdio>

namespace petfeat {

QString homeDir() { return QDir::homePath(); }
QString stateDir() { return homeDir() + QStringLiteral("/.local/state/desktop-pet"); }
QString configPath() { return homeDir() + QStringLiteral("/.config/desktop-pet/config.json"); }
QString memoryPath() { return stateDir() + QStringLiteral("/memory.json"); }

QJsonObject loadJsonObject(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError err{};
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !d.isObject())
        return {};
    return d.object();
}

bool saveJson(const QString &path, const QJsonObject &obj)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    return f.commit();
}

QByteArray asciiJson(const QJsonObject &obj)
{
    // Qt writes raw UTF-8; escape everything non-ASCII (as Python's json.dumps
    // does) so the output survives any console code page on Windows.
    const QString s = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    QByteArray o;
    o.reserve(s.size() + 16);
    for (const QChar c : s) {
        const ushort u = c.unicode();
        if (u < 0x80) {
            o.append(char(u));
        } else {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04x", u);   // UTF-16 units, surrogates included
            o.append(buf);
        }
    }
    return o;
}

void out(const QJsonObject &obj)
{
    const QByteArray b = asciiJson(obj) + '\n';
    std::fwrite(b.constData(), 1, size_t(b.size()), stdout);
    std::fflush(stdout);
}

} // namespace petfeat
