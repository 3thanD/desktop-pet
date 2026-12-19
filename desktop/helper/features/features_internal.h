// Internals of the features library (dock heist + talk brain), exposed for tests.
// Port of the dock-* and talk parts of scripts/helper.py.
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <optional>

namespace petfeat {

// ---- paths (same layout as helper.py; HOME = QDir::homePath(), i.e. %USERPROFILE% on Windows)
QString homeDir();
QString stateDir();      // ~/.local/state/desktop-pet
QString configPath();    // ~/.config/desktop-pet/config.json
QString memoryPath();    // <stateDir>/memory.json

// ---- json helpers
QJsonObject loadJsonObject(const QString &path);           // {} on any error / non-object
bool saveJson(const QString &path, const QJsonObject &obj); // atomic (QSaveFile)
QByteArray asciiJson(const QJsonObject &obj);               // compact, non-ASCII as \uXXXX (like json.dumps)
void out(const QJsonObject &obj);                           // asciiJson + "\n" on stdout

// ---- dock (visual-only goblin heist on Windows)
struct DockItem { QString id; QString icon; };
QString taskbarPinnedDir();          // "" when there is none (non-Windows without override)
QList<DockItem> pinnedItems();       // .lnk files in the pinned-taskbar folder (+ fallbacks on Windows)
QJsonObject dockInfo();
QJsonObject dockSteal(const QString &mode);
QJsonObject dockRestore();

// ---- talk (brain)
QString cleanText(const QString &text, int cap = 120);
QString canned(const QString &pet, const QString &trigger, const QString &word);
QStringList cannedPool(const QString &pet, const QString &trigger);   // for tests
QString personaFor(const QString &pet);
QString timeOfDay(int hour);
QString pyStr(const QJsonValue &v, const QString &dflt = QStringLiteral("?"));  // like Python's "%s" % v
// Returns {system, prompt}. nowSecs/hour/minute are injectable for tests.
QPair<QString, QString> buildPrompt(const QJsonObject &p, const QJsonObject &cfg, const QJsonObject &mem,
                                    const QString &userMsg, const QJsonArray &history,
                                    double nowSecs, int hour, int minute);
int autoCap(const QString &level);

QStringList claudeCandidates();      // fallbacks when `claude` is not on PATH
QString findClaude();
QStringList claudeArgs(const QString &system, const QString &prompt);   // flags identical to helper.py
// For a claude.cmd/.bat shim we never let untrusted text reach cmd.exe: these strip
// every character cmd.exe or the CRT would interpret, and build the /s /c line.
QString batchSafe(const QString &s);
std::optional<QString> batchCommandLine(const QString &batchPath, const QStringList &safeArgs);
std::optional<QString> askClaude(const QString &system, const QString &prompt);

QString activeContext();             // focused window "app - title" (only when brainContext is on)

QJsonObject talk(const QString &raw);

} // namespace petfeat
