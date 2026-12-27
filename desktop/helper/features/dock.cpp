// Goblin heist, Windows and macOS edition: VISUAL ONLY.
// (On a Mac the names come from the Dock's own preferences, also read-only.)
//
// On Omarchy, helper.py really edits nwg-dock's pinned list (with a journal and
// a backup) and restarts the dock, so the icon visibly vanishes or moves until
// the goblin brings it back. On Windows the equivalent would mean rewriting the
// Taskband registry blob, deleting/renaming .lnk files under "User Pinned\TaskBar"
// and restarting explorer.exe. We deliberately do none of that: it is fragile,
// undocumented, can lose a user's pins for good, and the friends-preview promise
// (docs/WINDOWS-PORT.md) is "never modify the user's taskbar, pinned items,
// registry or system settings". So:
//   dock-info    only READS the names of the pinned shortcuts (.lnk files),
//   dock-steal   picks one and reports success in helper.py's shape, but changes
//                nothing on the system; the goblin just runs off carrying a copy
//                of the icon and brings it back later,
//   dock-restore is a no-op success.
// The only file we write is a tiny flag in the pet's own state dir so that
// dock-info can report "heist": true like on Linux.
#include "features_internal.h"
#ifdef PET_HAVE_MAC_DOCK
#include "mac/mac_dock.h"
#endif

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QRandomGenerator>

namespace petfeat {

static QString heistFlagPath() { return stateDir() + QStringLiteral("/dock-heist-visual.json"); }

QString taskbarPinnedDir()
{
    const QString override = qEnvironmentVariable("DESKTOP_PET_TASKBAR_DIR");   // tests / unusual setups
    if (!override.isEmpty())
        return override;
#ifdef Q_OS_WIN
    const QString appData = qEnvironmentVariable("APPDATA");
    if (!appData.isEmpty())
        return QDir::fromNativeSeparators(appData)
               + QStringLiteral("/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar");
#elif defined(PET_HAVE_MAC_DOCK)
    return QStringLiteral("/Applications");   // the Dock always exists; pinnedItems() reads it
#endif
    return {};
}

QList<DockItem> pinnedItems()
{
    QList<DockItem> items;
#ifdef PET_HAVE_MAC_DOCK
    if (qEnvironmentVariableIsEmpty("DESKTOP_PET_TASKBAR_DIR")) {
        // id = bundle name, so the pet can find the icon again by name (iconPath)
        for (const auto &app : macDockApps())
            items.append({QFileInfo(app.second).completeBaseName(), app.second});
        if (items.size() < 2)
            items << DockItem{QStringLiteral("Calculator"), QStringLiteral("/System/Applications/Calculator.app")}
                  << DockItem{QStringLiteral("Notes"), QStringLiteral("/System/Applications/Notes.app")};
        return items;
    }
#endif
    const QString dir = taskbarPinnedDir();
    if (!dir.isEmpty()) {
        QDir d(dir);
        const QFileInfoList lnks = d.entryInfoList({QStringLiteral("*.lnk")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &fi : lnks)
            items.append({fi.completeBaseName(), QDir::fromNativeSeparators(fi.absoluteFilePath())});
    }
#ifdef Q_OS_WIN
    // Store-app pins have no .lnk here; top up with icons every Windows has so
    // the goblin still has something to "steal" (it's only pretend anyway).
    if (items.size() < 2) {
        const QString win = QDir::fromNativeSeparators(qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows")));
        const QList<DockItem> extras = {
            {QStringLiteral("File Explorer"), win + QStringLiteral("/explorer.exe")},
            {QStringLiteral("Notepad"), win + QStringLiteral("/System32/notepad.exe")},
        };
        for (const DockItem &e : extras) {
            bool have = false;
            for (const DockItem &i : items)
                have = have || i.id.compare(e.id, Qt::CaseInsensitive) == 0;
            if (!have && QFileInfo::exists(e.icon) && items.size() < 2)
                items.append(e);
        }
    }
#endif
    return items;
}

static QJsonArray toJson(const QList<DockItem> &items)
{
    QJsonArray a;
    for (const DockItem &i : items)
        a.append(QJsonObject{{"id", i.id}, {"icon", i.icon}});
    return a;
}

QJsonObject dockInfo()
{
    const QList<DockItem> items = pinnedItems();
    const bool have = !taskbarPinnedDir().isEmpty();
    return QJsonObject{
        {"ok", true},
        {"installed", have},                 // the taskbar always exists on Windows
        {"running", have},
        {"heist", QFile::exists(heistFlagPath())},
        {"pinned", toJson(items)},
        {"visualOnly", true},
    };
}

QJsonObject dockSteal(const QString &modeIn)
{
    const QString mode = modeIn == QLatin1String("hide") ? QStringLiteral("hide") : QStringLiteral("move");
    const QList<DockItem> items = pinnedItems();
    const bool installed = !taskbarPinnedDir().isEmpty();
    if (!installed || items.size() < 2) {
        DockItem pick = items.isEmpty() ? DockItem{QStringLiteral("File Explorer"), QStringLiteral("system-file-manager")}
                                        : items.at(QRandomGenerator::global()->bounded(int(items.size())));
        return QJsonObject{{"ok", true}, {"applied", false},
                           {"reason", installed ? "too few pinned icons" : "dock not installed"},
                           {"id", pick.id}, {"icon", pick.icon}};
    }
    const DockItem pick = items.at(QRandomGenerator::global()->bounded(int(items.size())));
    // Nothing on the system changes; only the pet's own flag file is written.
    saveJson(heistFlagPath(), QJsonObject{{"mode", mode}, {"id", pick.id},
                                          {"since", QDateTime::currentMSecsSinceEpoch() / 1000.0}});
    // Same shape as helper.py's success. "applied": true keeps PetCore's flavour
    // text ("stole and moved the X icon") instead of "the dock is not installed".
    return QJsonObject{{"ok", true}, {"applied", true}, {"mode", mode}, {"id", pick.id},
                       {"icon", pick.icon}, {"restarted", false}, {"visualOnly", true}};
}

QJsonObject dockRestore()
{
    const bool restored = QFile::exists(heistFlagPath());
    QFile::remove(heistFlagPath());
    return QJsonObject{{"ok", true}, {"restored", restored}, {"restarted", false}};
}

} // namespace petfeat
