// Unit tests for pet_features (runs on Linux; Windows-only branches are noted in
// the report). Uses a temp HOME, a temp "pinned taskbar" folder and a fake
// `claude` script on PATH, so it never touches the real user or network.
#include "../features_internal.h"
#include "../../adapter.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

// Stub for the helper's compositor detection (B's code provides the real one).
static bool g_fakeActive = false;
class StubComp : public Compositor {
public:
    QString name() const override { return "stub"; }
    bool available() const override { return true; }
    QList<Monitor> monitors() const override { return {}; }
    std::optional<Monitor> focusedMonitor() const override { return std::nullopt; }
    std::optional<QList<Window>> listWindows() const override { return std::nullopt; }
    std::optional<ActiveWindow> activeWindow() const override { return ActiveWindow{"wezterm-gui", "build & test"}; }
    std::optional<QPoint> cursorPos() const override { return std::nullopt; }
};
std::unique_ptr<Compositor> detectCompositor()
{
    if (!g_fakeActive) return nullptr;
    return std::make_unique<StubComp>();
}

using namespace petfeat;

class TstFeatures : public QObject {
    Q_OBJECT
    QTemporaryDir home, bin, pins;
    QByteArray origPath;
    QJsonObject parity;

    void writeFile(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    void fakeClaude(const QByteArray &body)
    {
        const QString p = bin.path() + "/claude";
        writeFile(p, "#!/bin/sh\n" + body);
        QFile::setPermissions(p, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    QJsonObject memory() { return loadJsonObject(memoryPath()); }
    QStringList recordedArgs()
    {
        QFile f(bin.path() + "/args.txt");
        if (!f.open(QIODevice::ReadOnly)) return {};
        QStringList l = QString::fromUtf8(f.readAll()).split('\n');
        if (!l.isEmpty() && l.last().isEmpty()) l.removeLast();
        return l;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(home.isValid() && bin.isValid() && pins.isValid());
        qputenv("HOME", home.path().toUtf8());
        origPath = qgetenv("PATH");
        qputenv("PATH", bin.path().toUtf8() + ":/usr/bin:/bin");
        QCOMPARE(homeDir(), home.path());
        QFile pf(QStringLiteral(PARITY_JSON));
        QVERIFY(pf.open(QIODevice::ReadOnly));
        parity = QJsonDocument::fromJson(pf.readAll()).object();
        QVERIFY(!parity.isEmpty());
    }

    void init()
    {
        QDir(home.path()).removeRecursively();
        QDir().mkpath(home.path());
        QFile::remove(bin.path() + "/claude");
        QFile::remove(bin.path() + "/args.txt");
        g_fakeActive = false;
    }

    // ---------------------------------------------------------------- pure logic
    void cleanTextParity()
    {
        for (const QJsonValue &v : parity["clean"].toArray()) {
            const QJsonArray c = v.toArray();
            const int cap = c.size() > 2 ? c[2].toInt() : 120;
            QCOMPARE(cleanText(c[0].toString(), cap), c[1].toString());
        }
    }

    void promptParity()
    {
        const double now = parity["now"].toDouble();
        for (const QJsonValue &v : parity["prompts"].toArray()) {
            const QJsonObject c = v.toObject(), in = c["in"].toObject();
            const auto sp = buildPrompt(in["p"].toObject(), in["cfg"].toObject(), in["mem"].toObject(),
                                        in["msg"].toString(), in["history"].toArray(), now,
                                        parity["hour"].toInt(), parity["minute"].toInt());
            QString sys = c["system"].toString(), pr = c["prompt"].toString();
            sys.replace("human's Linux desktop", "human's Windows desktop");
            pr.replace("Omarchy theme:", "Windows theme:");
            QCOMPARE(sp.first, sys);
            QCOMPARE(sp.second, pr);
        }
    }

    void cannedLines()
    {
        QCOMPARE(cannedPool("goblin", "heist").size(), 3);
        QVERIFY(cannedPool("goblin", "heist").contains("Yoink! That icon's mine now!"));
        QCOMPARE(cannedPool("nope", "click"), cannedPool("slime", "click"));   // unknown pet -> slime
        QCOMPARE(cannedPool("cat", "fetch"), QStringList({"Again! Again!", "Got it!", "*drops the ball at your feet*"}));
        QCOMPARE(cannedPool("cat", "weird-trigger"), cannedPool("cat", "auto"));
        for (int i = 0; i < 30; ++i) {
            const QString l = canned("cat", "meal", "grep");
            QVERIFY(!l.contains("{word}"));
            QVERIFY(cannedPool("cat", "meal").contains(QString(l).replace("grep", "{word}")) ||
                    cannedPool("cat", "meal").contains(l));
        }
        QVERIFY(!canned("slime", "meal", "").contains("{word}"));
        QCOMPARE(autoCap("low"), 8);
        QCOMPARE(autoCap("high"), 30);
        QCOMPARE(autoCap("bogus"), 8);
        QCOMPARE(timeOfDay(4), QString("night"));
        QCOMPARE(timeOfDay(5), QString("morning"));
        QCOMPARE(timeOfDay(22), QString("evening"));
    }

    void asciiJsonOutput()
    {
        const QByteArray b = asciiJson(QJsonObject{{"text", QString::fromUtf8("caf\xc3\xa9 \xe2\x80\xa6")}, {"ok", true}});
        for (char c : b) QVERIFY(uchar(c) < 0x80);
        QVERIFY(b.contains("\\u00e9"));
        QVERIFY(b.contains("\\u2026"));
        QCOMPARE(QJsonDocument::fromJson(b).object()["text"].toString(), QString::fromUtf8("caf\xc3\xa9 \xe2\x80\xa6"));
    }

    void claudeFlagsMatchLinux()
    {
        const QStringList a = claudeArgs("SYS", "PROMPT");
        QCOMPARE(a, QStringList({"-p", "--model", "haiku", "--system-prompt", "SYS", "--tools", "",
                                 "--strict-mcp-config", "--mcp-config", "{\"mcpServers\":{}}",
                                 "--no-session-persistence", "--setting-sources", "", "PROMPT"}));
    }

    void batchLineIsInert()
    {
        QCOMPARE(batchSafe("Grub & co | \"100%\" ^x <y> !z \\w\nq"), QString("Grub  co  100 x y z w q"));
        QStringList flags = claudeArgs(batchSafe("a&b"), "x");
        flags.removeLast();
        const auto line = batchCommandLine("C:/Users/A&B/AppData/Roaming/npm/claude.cmd", flags);
        QVERIFY(line.has_value());
        QVERIFY(line->startsWith("/d /v:off /s /c \"\"C:\\Users\\A&B\\AppData\\Roaming\\npm\\claude.cmd\""));
        QVERIFY(line->contains(" \"{\\\"mcpServers\\\":{}}\""));
        QVERIFY(line->endsWith("\"\"\""));   // last arg "" then the closing quote of /c
        // anything cmd.exe could interpret is refused outright
        QVERIFY(!batchCommandLine("C:/x/claude.cmd", {"a&b"}).has_value());
        QVERIFY(!batchCommandLine("C:/x/claude.cmd", {"100%"}).has_value());
        QVERIFY(!batchCommandLine("C:/x/claude.cmd", {"a\\b"}).has_value());
        QVERIFY(!batchCommandLine("C:/%TEMP%/claude.cmd", {}).has_value());
    }

    // ---------------------------------------------------------------- talk end to end
    void talkUsesClaudeCli()
    {
        fakeClaude("for a in \"$@\"; do printf '%s\\n' \"$a\" >> \"$(dirname \"$0\")/args.txt\"; done\n"
                   "pwd > \"$(dirname \"$0\")/cwd.txt\"\n"
                   "printf '\\033[1m**Hello** `human`!\\033[0m\\n'\n");
        const QJsonObject r = talk("{\"trigger\":\"click\",\"event\":\"got petted by my human\",\"allowClaude\":true,\"pet\":\"cat\"}");
        QCOMPARE(r["source"].toString(), QString("claude"));
        QCOMPARE(r["text"].toString(), QString("Hello human!"));
        const QStringList a = recordedArgs();
        QCOMPARE(a.value(0), QString("-p"));
        QCOMPARE(a.value(2), QString("haiku"));
        QVERIFY(a.value(4).contains("aloof, sarcastic little cat"));
        QVERIFY(a.join('\n').contains("--strict-mcp-config\n--mcp-config\n{\"mcpServers\":{}}\n--no-session-persistence"));
        QVERIFY(a.join('\n').contains("Your human just petted you"));
        QFile cwd(bin.path() + "/cwd.txt");
        QVERIFY(cwd.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(cwd.readAll()).trimmed(), QDir(stateDir()).canonicalPath());
        const QJsonObject mem = memory();
        QCOMPARE(mem["events"].toArray().size(), 1);
        QCOMPARE(mem["lines"].toArray().last().toObject()["text"].toString(), QString("Hello human!"));
        QCOMPARE(mem["auto"].toArray().size(), 1);   // automatic call counted
    }

    void userChatNotRateLimited()
    {
        fakeClaude("echo 'sure thing'\n");
        writeFile(configPath(), "{\"chatty\":\"off\"}");
        const QJsonObject r = talk("{\"trigger\":\"chat\",\"message\":\"hello **pet**\",\"history\":[{\"who\":\"user\",\"text\":\"yo\"}]}");
        QCOMPARE(r["source"].toString(), QString("claude"));
        const QJsonArray ev = memory()["events"].toArray();
        QCOMPARE(ev.last().toObject()["text"].toString(), QString("my human said: hello pet"));
        QCOMPARE(memory()["auto"].toArray().size(), 0);   // user-initiated calls are not counted
    }

    void rateLimitFallsBackToCanned()
    {
        fakeClaude("touch \"$(dirname \"$0\")/args.txt\"; echo nope\n");
        const double now = QDateTime::currentMSecsSinceEpoch() / 1000.0;
        QJsonArray autos;
        for (int i = 0; i < 8; ++i) autos.append(now - 60 * i);
        autos.append(now - 7200);   // stale, trimmed
        saveJson(memoryPath(), QJsonObject{{"auto", autos}});
        const QJsonObject r = talk("{\"trigger\":\"wake\",\"allowClaude\":true,\"pet\":\"dragon\"}");
        QCOMPARE(r["source"].toString(), QString("canned"));
        QVERIFY(cannedPool("dragon", "wake").contains(r["text"].toString()));
        QVERIFY(!QFile::exists(bin.path() + "/args.txt"));   // claude not called
        QCOMPARE(memory()["auto"].toArray().size(), 8);
    }

    void cannedWhenClaudeFailsOrMissingOrBrainOff()
    {
        // missing
        QJsonObject r = talk("{\"trigger\":\"meal\",\"event\":\"ate \\\"grep\\\"\",\"allowClaude\":true,\"pet\":\"cat\"}");
        QCOMPARE(r["source"].toString(), QString("canned"));
        QVERIFY(!r["text"].toString().contains("{word}"));
        // failing
        fakeClaude("echo boom; exit 3\n");
        r = talk("{\"trigger\":\"click\",\"allowClaude\":true,\"pet\":\"goblin\"}");
        QCOMPARE(r["source"].toString(), QString("canned"));
        QVERIFY(cannedPool("goblin", "click").contains(r["text"].toString()));
        // brain off
        fakeClaude("echo should-not-run\n");
        writeFile(configPath(), "{\"brain\":false}");
        r = talk("{\"trigger\":\"say\",\"message\":\"hi\"}");
        QCOMPARE(r["source"].toString(), QString("canned"));
        QVERIFY(cannedPool("slime", "say").contains(r["text"].toString()));
        // not allowed (allowClaude false, automatic trigger)
        writeFile(configPath(), "{}");
        r = talk("{\"trigger\":\"auto\",\"pet\":\"cat\"}");
        QCOMPARE(r["source"].toString(), QString("canned"));
    }

    void silentAndTrimming()
    {
        for (int i = 0; i < 25; ++i)
            QCOMPARE(talk(QString("{\"event\":\"event %1\",\"silent\":true}").arg(i)),
                     QJsonObject({{"text", ""}, {"source", "silent"}}));
        QJsonArray ev = memory()["events"].toArray();
        QCOMPARE(ev.size(), 20);
        QCOMPARE(ev.first().toObject()["text"].toString(), QString("event 5"));
        QCOMPARE(ev.last().toObject()["text"].toString(), QString("event 24"));
        for (int i = 0; i < 22; ++i) talk("{\"trigger\":\"click\"}");
        QCOMPARE(memory()["lines"].toArray().size(), 20);
        // garbage payload / garbage memory never crash
        writeFile(memoryPath(), "not json");
        QCOMPARE(talk("{{{")["source"].toString(), QString("canned"));
        QVERIFY(memory()["lines"].isArray());
    }

    void brainContextOptIn()
    {
        fakeClaude("for a in \"$@\"; do printf '%s\\n' \"$a\" >> \"$(dirname \"$0\")/args.txt\"; done; echo ok\n");
        g_fakeActive = true;
        writeFile(configPath(), "{\"brainContext\":true}");
        talk("{\"trigger\":\"say\",\"message\":\"hi\"}");
        QVERIFY(recordedArgs().join('\n').contains("Extra desktop context the user opted in to share: focused window: wezterm-gui - build & test"));
        QFile::remove(bin.path() + "/args.txt");
        writeFile(configPath(), "{}");
        talk("{\"trigger\":\"say\",\"message\":\"hi\"}");
        QVERIFY(!recordedArgs().join('\n').contains("Extra desktop context"));
    }

    // ---------------------------------------------------------------- dock (visual only)
    void dockVisualOnly()
    {
        qputenv("DESKTOP_PET_TASKBAR_DIR", pins.path().toUtf8());
        writeFile(pins.path() + "/Firefox.lnk", "L");
        writeFile(pins.path() + "/File Explorer.lnk", "L");
        writeFile(pins.path() + "/desktop.ini", "x");
        auto snapshot = [&]() {
            QStringList s;
            for (const QFileInfo &fi : QDir(pins.path()).entryInfoList(QDir::Files))
                s << fi.fileName() + QString::number(fi.size()) + fi.lastModified().toString(Qt::ISODateWithMs);
            return s;
        };
        const QStringList before = snapshot();

        QJsonObject info = dockInfo();
        QCOMPARE(info["ok"].toBool(), true);
        QCOMPARE(info["installed"].toBool(), true);
        QCOMPARE(info["heist"].toBool(), false);
        const QJsonArray pinned = info["pinned"].toArray();
        QCOMPARE(pinned.size(), 2);
        QCOMPARE(pinned[0].toObject()["id"].toString(), QString("File Explorer"));
        QCOMPARE(pinned[0].toObject()["icon"].toString(), pins.path() + "/File Explorer.lnk");
        QCOMPARE(pinned[1].toObject()["id"].toString(), QString("Firefox"));

        for (const QString mode : {"move", "hide"}) {
            const QJsonObject s = dockSteal(mode);
            for (const char *k : {"ok", "applied", "mode", "id", "icon", "restarted"})
                QVERIFY2(s.contains(k), k);
            QCOMPARE(s["applied"].toBool(), true);
            QCOMPARE(s["mode"].toString(), mode);
            QVERIFY(s["id"].toString() == "Firefox" || s["id"].toString() == "File Explorer");
            QVERIFY(s["icon"].toString().endsWith(s["id"].toString() + ".lnk"));
            QCOMPARE(dockInfo()["heist"].toBool(), true);
            const QJsonObject r = dockRestore();
            QCOMPARE(r, QJsonObject({{"ok", true}, {"restored", true}, {"restarted", false}}));
            QCOMPARE(dockInfo()["heist"].toBool(), false);
        }
        QCOMPARE(dockRestore()["restored"].toBool(), false);   // idempotent no-op
        QCOMPARE(snapshot(), before);                          // nothing on "the system" changed

        // too few pinned -> applied false, like helper.py
        QFile::remove(pins.path() + "/Firefox.lnk");
        const QJsonObject few = dockSteal("move");
        QCOMPARE(few["applied"].toBool(), false);
        QCOMPARE(few["reason"].toString(), QString("too few pinned icons"));
        qunsetenv("DESKTOP_PET_TASKBAR_DIR");
#if defined(Q_OS_MACOS)
        // The Mac Dock always exists; its apps are read (never changed) through mac_dock.
        QCOMPARE(dockInfo()["installed"].toBool(), true);
        QVERIFY(dockInfo()["pinned"].toArray().size() >= 2);
        QCOMPARE(dockSteal("hide")["visualOnly"].toBool(), true);
        QCOMPARE(dockRestore()["ok"].toBool(), true);
#elif !defined(Q_OS_WIN)
        QCOMPARE(dockInfo()["installed"].toBool(), false);
        QCOMPARE(dockInfo()["pinned"].toArray().size(), 0);
        QCOMPARE(dockSteal("hide")["reason"].toString(), QString("dock not installed"));
#endif
    }
};

QTEST_GUILESS_MAIN(TstFeatures)
#include "tst_features.moc"
