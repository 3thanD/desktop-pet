// Brain: faithful port of helper.py's `talk` (event log in memory.json, personas,
// automatic-call rate limit, canned fallback). Speech comes from the user's own
// local `claude` CLI, run exactly as on Linux (haiku, no tools, no MCP servers,
// no session persistence, no settings, 30 s timeout). Nothing here opens a
// network connection itself.
#include "features_internal.h"
#include "../adapter.h"

#include <QDateTime>
#include <QDeadlineTimer>
#include <QJsonDocument>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace petfeat {

using Pool = QHash<QString, QStringList>;

static const QHash<QString, QString> &personas()
{
    static const QHash<QString, QString> p = {
        {"slime", "You are a bubbly, clingy little slime. You adore your human, wobble when excited, "
                  "speak in short gushy sentences and get a bit needy when ignored."},
        {"cat", "You are an aloof, sarcastic little cat. You act unimpressed by everything, are dry and witty, "
                "and only grudgingly admit you like your human."},
        {"dragon", "You are a dramatic, grandiose baby dragon. You speak as if you were an ancient, mighty wyrm, "
                   "even though you are tiny, and you are very proud of your fire breath."},
        {"goblin", "You are a mischievous, scheming little goblin. You brag about the dock icons you steal, "
                   "plot harmless pranks and cackle a lot, but you always give the icons back."},
    };
    return p;
}

static const QHash<QString, Pool> &cannedTable()
{
    static const QHash<QString, Pool> c = {
        {"slime", {
            {"click", {"Hehe, that tickles!", "More pats please!", "*happy wobble*", "I love you sooo much!"}},
            {"meal", {"Nom nom! Crunchy letters!", "Yummy, tasted like {word}!", "*blorp* so good!"}},
            {"wake", {"Mmh... five more minutes...", "Oh! Hi! I was dreaming of you!"}},
            {"auto", {"*jiggles*", "Are you still there? Hi!", "I'm a happy little blob.", "Pet me pet me!"}},
            {"say", {"*wobbles excitedly*", "Yes! Whatever you say!", "Ooh, tell me more!"}},
            {"fire", {"Hot hot hot!"}}, {"heist", {"Oops?"}},
        }},
        {"cat", {
            {"click", {"...fine. You may continue.", "Don't make it weird.", "*tolerates you*", "Mrrp. Acceptable."}},
            {"meal", {"{word}? Bland. Needs salt.", "I've had better letters.", "*crunch* adequate."}},
            {"wake", {"Did you just wake me? Bold.", "I was not asleep. I was thinking."}},
            {"auto", {"*stares at your cursor*", "I knocked a pixel off your screen.", "Feed me. Or don't. Whatever."}},
            {"say", {"Mhm. Fascinating.", "Is that so.", "*slow blink*"}},
            {"fire", {"Not my department."}}, {"heist", {"Not my department."}},
        }},
        {"dragon", {
            {"click", {"You dare touch the mighty dragon? ...do it again.", "Bow before me! Also, thanks.", "*proud snort*"}},
            {"meal", {"I have devoured \"{word}\"! Tremble!", "Your letters fuel my eternal flame!", "A worthy feast."}},
            {"wake", {"WHO DISTURBS MY SLUMBER?", "The ancient one awakens... yawn."}},
            {"auto", {"Behold my magnificence!", "One day I shall be enormous.", "I sense letters nearby..."}},
            {"say", {"Your words please the dragon.", "Hah! Mortal, you amuse me."}},
            {"fire", {"BURN! Your text is now gloriously red!", "Witness my flame!", "Toasted. Perfectly."}},
            {"heist", {"Hoard it all!"}},
        }},
        {"goblin", {
            {"click", {"Hands off the loot!", "Heh heh, you didn't see nothin'.", "*cackles*"}},
            {"meal", {"Snack stolen, snack eaten.", "Mine now. Nom."}},
            {"wake", {"I wasn't sleeping, I was SCHEMING.", "Wha-? Who's there? My loot!"}},
            {"auto", {"Nice dock you got there...", "Heh heh heh.", "I'm planning something. Don't worry about it."}},
            {"say", {"Heh, a deal? I'm listening.", "Whatever you say, boss. *crosses fingers*"}},
            {"fire", {"Ooh, shiny."}},
            {"heist", {"Yoink! That icon's mine now!", "Heh heh, finders keepers!", "Fine, fine, you can have it back."}},
        }},
    };
    return c;
}

static const Pool &generic()
{
    static const Pool g = {
        {"fetch", {"Again! Again!", "Got it!", "*drops the ball at your feet*"}},
        {"evolve", {"I feel... different. Bigger!", "Look at me now!", "Whoa, I evolved!"}},
        {"buddy-fail", {"Ouch, that one failed.", "Oof. Try again?", "*winces*"}},
        {"buddy-test", {"Tests passed! Woo!", "All green!", "*happy dance*"}},
        {"buddy-push", {"Pushed! Victory!", "Ship it!", "*victory dance*"}},
        {"buddy-done", {"Done! That took a while.", "Finished!", "*hop* all done!"}},
    };
    return g;
}

int autoCap(const QString &level)   // automatic Claude calls per hour
{
    static const QHash<QString, int> cap = {{"off", 0}, {"low", 8}, {"normal", 16}, {"high", 30}};
    return cap.value(level, 8);
}

QString personaFor(const QString &pet) { return personas().value(pet, personas().value("slime")); }

QStringList cannedPool(const QString &pet, const QString &trigger)
{
    const Pool &lines = cannedTable().contains(pet) ? cannedTable()[pet] : cannedTable()["slime"];
    if (!lines.value(trigger).isEmpty())
        return lines.value(trigger);
    if (!generic().value(trigger).isEmpty())
        return generic().value(trigger);
    return lines.value("auto");
}

QString canned(const QString &pet, const QString &trigger, const QString &word)
{
    const QStringList pool = cannedPool(pet, trigger);
    QString line = pool.at(QRandomGenerator::global()->bounded(int(pool.size())));
    return line.replace(QStringLiteral("{word}"), word.isEmpty() ? QStringLiteral("letters") : word);
}

QString timeOfDay(int h)
{
    if (5 <= h && h < 12) return QStringLiteral("morning");
    if (12 <= h && h < 17) return QStringLiteral("afternoon");
    if (17 <= h && h < 23) return QStringLiteral("evening");
    return QStringLiteral("night");
}

static QString pyStrip(QString s, const QString &chars)
{
    int a = 0, b = s.size();
    while (a < b && chars.contains(s.at(a))) ++a;
    while (b > a && chars.contains(s.at(b - 1))) --b;
    return s.mid(a, b - a);
}

QString cleanText(const QString &text, int cap)
{
    // Display text only: strip escapes, markdown and control chars, one line, capped.
    static const QRegularExpression ansi(QStringLiteral("\\x1b\\[[0-9;?]*[ -/]*[@-~]|\\x1b\\][^\\x07]*\\x07"));
    static const QRegularExpression ctrl(QStringLiteral("[\\x00-\\x1f\\x7f]"));
    static const QRegularExpression md(QStringLiteral("[_`#>|]+|\\*\\*"));
    static const QRegularExpression ws(QStringLiteral("\\s+"), QRegularExpression::UseUnicodePropertiesOption);
    QString t = text;
    t.replace(ansi, QString());
    t.replace(ctrl, QStringLiteral(" "));
    t.replace(md, QString());
    t.replace(ws, QStringLiteral(" "));
    t = t.trimmed();
    t = pyStrip(t, QStringLiteral("\"")).trimmed();
    if (t.size() > cap) {
        QString cut = t.left(cap - 1);
        if (cut.mid(cap / 2).contains(QLatin1Char(' ')))
            cut = cut.left(cut.lastIndexOf(QLatin1Char(' ')));
        t = pyStrip(cut, QStringLiteral(",;: ")) + QString(QChar(0x2026));
    }
    return t;
}

QString pyStr(const QJsonValue &v, const QString &dflt)
{
    switch (v.type()) {
    case QJsonValue::Undefined: return dflt;
    case QJsonValue::Null: return QStringLiteral("None");
    case QJsonValue::Bool: return v.toBool() ? QStringLiteral("True") : QStringLiteral("False");
    case QJsonValue::String: return v.toString();
    case QJsonValue::Double: {
        const double d = v.toDouble();
        if (std::isfinite(d) && d == std::floor(d) && std::fabs(d) < 1e15)
            return QString::number(qint64(d));
        return QString::number(d, 'g', 12);
    }
    default: return dflt;
    }
}

static bool truthy(const QJsonValue &v)
{
    switch (v.type()) {
    case QJsonValue::Bool: return v.toBool();
    case QJsonValue::Double: return v.toDouble() != 0;
    case QJsonValue::String: return !v.toString().isEmpty();
    case QJsonValue::Array: return !v.toArray().isEmpty();
    case QJsonValue::Object: return !v.toObject().isEmpty();
    default: return false;
    }
}

// Python's `a or b or c` for strings
static QString orStr(std::initializer_list<QJsonValue> vals, const QString &last = QString())
{
    for (const QJsonValue &v : vals)
        if (truthy(v)) return pyStr(v);
    return last;
}

static QJsonArray tail(const QJsonArray &a, int n)
{
    QJsonArray r;
    for (int i = qMax(0, int(a.size()) - n); i < a.size(); ++i)
        r.append(a.at(i));
    return r;
}

QPair<QString, QString> buildPrompt(const QJsonObject &p, const QJsonObject &cfg, const QJsonObject &mem,
                                    const QString &userMsg, const QJsonArray &history,
                                    double nowSecs, int hour, int minute)
{
    const QString pet = orStr({p.value("pet"), cfg.value("pet")}, QStringLiteral("slime"));
    const QJsonObject names = cfg.value("names").toObject();
    const QString name = orStr({p.value("name"), names.value(pet)}, QString());
    const QJsonValue personasCfg = cfg.value("persona");
    QString persona;
    if (personasCfg.isObject())
        persona = orStr({personasCfg.toObject().value(pet)}, QString());
    if (persona.isEmpty())
        persona = personaFor(pet);
    const QString who = !name.isEmpty() ? name : QStringLiteral("an as-yet unnamed little ") + pet + QStringLiteral(" (you would love a name)");
    const QString stage = orStr({p.value("stage")}, QString());
    const QString system =
        QStringLiteral("You are ") + who + QStringLiteral(", a tiny pixel-art desktop pet (")
        + (stage.isEmpty() ? QString() : stage + QStringLiteral(" ")) + pet
        + QStringLiteral(") living on your human's Windows desktop. ") + persona
        + QStringLiteral(" Always stay in character. Reply with exactly ONE short line of plain text, at most 100 characters. "
                         "No markdown, no lists, no quotes around the line, no stage directions longer than three words, no hashtags. "
                         "You cannot do anything except talk; never offer to run commands or open things.");

    QStringList lines;
    lines << QStringLiteral("Right now: %1 (%2:%3), Windows theme: %4.")
                 .arg(timeOfDay(hour))
                 .arg(hour, 2, 10, QLatin1Char('0'))
                 .arg(minute, 2, 10, QLatin1Char('0'))
                 .arg(pyStr(p.value("theme")));
    lines << QStringLiteral("Your stats out of 100: hunger fullness %1, happiness %2, energy %3. Mood: %4. Age: %5 days.")
                 .arg(pyStr(p.value("hunger")), pyStr(p.value("happiness")), pyStr(p.value("energy")),
                      pyStr(p.value("mood")), pyStr(p.value("ageDays")));
    if (truthy(p.value("accessory")))
        lines << QStringLiteral("You are wearing: %1.").arg(pyStr(p.value("accessory")));
    const QJsonArray ev = tail(mem.value("events").toArray(), 8);
    if (!ev.isEmpty()) {
        lines << QStringLiteral("Recent events (oldest first):");
        for (const QJsonValue &e : ev) {
            const QJsonObject o = e.toObject();
            const double t = o.contains("t") ? o.value("t").toDouble() : nowSecs;
            const int ago = int((nowSecs - t) / 60);   // int() truncates like Python
            lines << QStringLiteral("- %1 (%2 min ago)").arg(pyStr(o.value("text"), QString())).arg(ago);
        }
    }
    const QJsonArray said = tail(mem.value("lines").toArray(), 5);
    if (!said.isEmpty()) {
        QStringList s;
        for (const QJsonValue &x : said)
            s << pyStr(x.toObject().value("text"), QString());
        lines << QStringLiteral("Things you said recently (don't repeat them): ") + s.join(QStringLiteral(" | "));
    }
    if (truthy(p.value("context")))
        lines << QStringLiteral("Extra desktop context the user opted in to share: ") + pyStr(p.value("context"));
    const QString trig = p.contains("trigger") ? pyStr(p.value("trigger")) : QStringLiteral("auto");
    if (!userMsg.isEmpty()) {
        if (!history.isEmpty()) {
            lines << QStringLiteral("Conversation so far:");
            for (const QJsonValue &h : tail(history, 8)) {
                const QJsonObject o = h.toObject();
                lines << QStringLiteral("%1: %2").arg(o.value("who").toString() == QLatin1String("user") ? QStringLiteral("Human") : name,
                                                      pyStr(o.value("text"), QString()));
            }
        }
        lines << QStringLiteral("Your human says to you: ") + userMsg;
        lines << QStringLiteral("Reply to them in character.");
    } else {
        static const QHash<QString, QString> whatMap = {
            {"meal", "You just finished eating. React to it."},
            {"click", "Your human just petted you (clicked on you). React."},
            {"wake", "Your human just woke you up. React."},
            {"fire", "You just breathed fire at some terminal text. React."},
            {"heist", "React to what you just did with the dock icon."},
            {"fetch", "You just brought the ball back after a game of fetch. React."},
            {"evolve", "You just evolved into a new form! React with excitement, in character."},
            {"buddy-fail", "Your human's terminal command failed. Commiserate briefly, in character."},
            {"buddy-test", "Your human's tests just passed. Cheer, in character."},
            {"buddy-push", "Your human just pushed their code. Celebrate, in character."},
            {"buddy-done", "A long-running command of your human's just finished. Announce it, in character."},
        };
        QString what = whatMap.value(trig, QStringLiteral("Say something spontaneous to your human, inspired by your mood or recent events."));
        if (truthy(p.value("event")))
            what = QStringLiteral("This just happened: ") + pyStr(p.value("event")) + QStringLiteral(". ") + what;
        lines << what;
    }
    return {system, lines.join(QLatin1Char('\n'))};
}

// ------------------------------------------------------------------ claude CLI

QStringList claudeCandidates()
{
    const QString h = homeDir();
#ifdef Q_OS_WIN
    const QString appData = QDir::fromNativeSeparators(qEnvironmentVariable("APPDATA"));
    const QString local = QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA"));
    QStringList c = {
        h + "/.local/bin/claude.exe",            // native installer
        h + "/.claude/local/claude.exe",
        h + "/.claude/local/claude.cmd",
        h + "/.bun/bin/claude.exe",
        h + "/scoop/shims/claude.exe",
    };
    if (!appData.isEmpty()) c << appData + "/npm/claude.cmd";   // npm -g
    if (!local.isEmpty()) {
        c << local + "/pnpm/claude.cmd" << local + "/Volta/bin/claude.exe"
          << local + "/mise/shims/claude.exe" << local + "/Programs/claude/claude.exe";
    }
    return c;
#else
    return {
        h + "/.local/bin/claude",
        h + "/.claude/local/claude",
        h + "/.local/share/mise/shims/claude",
        h + "/.local/share/mise/installs/claude/latest/claude",
        h + "/.npm-global/bin/claude",
        h + "/.local/share/npm/bin/claude",
        h + "/.bun/bin/claude",
        // Homebrew: apps opened from Finder don't get the shell's PATH
        QStringLiteral("/opt/homebrew/bin/claude"),
        QStringLiteral("/usr/local/bin/claude"),
    };
#endif
}

static bool runnable(const QString &p)
{
    const QFileInfo fi(p);
    if (!fi.isFile())
        return false;
#ifdef Q_OS_WIN
    const QString s = fi.suffix().toLower();
    return s == "exe" || s == "cmd" || s == "bat";   // never the extension-less sh shim npm also writes
#else
    return fi.isExecutable();
#endif
}

QString findClaude()
{
    // On Windows QStandardPaths::findExecutable tries the PATHEXT suffixes (.exe, .cmd, ...).
    const QString p = QStandardPaths::findExecutable(QStringLiteral("claude"));
    if (!p.isEmpty() && runnable(p))
        return p;
    for (const QString &c : claudeCandidates())
        if (runnable(c))
            return c;
    return {};
}

static QStringList claudeFlags(const QString &system)
{
    return {"-p", "--model", "haiku", "--system-prompt", system, "--tools", "",
            "--strict-mcp-config", "--mcp-config", "{\"mcpServers\":{}}", "--no-session-persistence",
            "--setting-sources", ""};
}

QStringList claudeArgs(const QString &system, const QString &prompt)
{
    return claudeFlags(system) << prompt;
}

QString batchSafe(const QString &s)
{
    QString r;
    r.reserve(s.size());
    for (const QChar c : s) {
        if (c.unicode() < 0x20 || c.unicode() == 0x7f) { r += QLatin1Char(' '); continue; }
        if (QStringLiteral("\"%!^&|<>\\").contains(c)) continue;
        r += c;
    }
    return r;
}

std::optional<QString> batchCommandLine(const QString &batchPath, const QStringList &args)
{
    // cmd.exe /d /v:off /s /c ""C:\path\claude.cmd" "arg" "arg" ..."
    // The path is quoted first (so & ( ) etc. in a user name stay literal) and
    // must not contain " or %. Args may contain only characters that are inert
    // for cmd.exe; a literal " is escaped for the CRT as \" (no backslashes are
    // allowed in args, so there are no backslash-run ambiguities).
    QString path = batchPath;
    path.replace(QLatin1Char('/'), QLatin1Char('\\'));   // native separators on any host (testable on Linux)
    for (const QChar c : path)
        if (c == QLatin1Char('"') || c == QLatin1Char('%') || c.unicode() < 0x20)
            return std::nullopt;
    QString line = QStringLiteral("/d /v:off /s /c \"\"") + path + QLatin1Char('"');
    for (const QString &a : args) {
        for (const QChar c : a)
            if (c.unicode() < 0x20 || c.unicode() == 0x7f || QStringLiteral("%!^&|<>\\").contains(c))
                return std::nullopt;
        QString q = a;
        q.replace(QLatin1String("\""), QLatin1String("\\\""));
        line += QStringLiteral(" \"") + q + QLatin1Char('"');
    }
    line += QLatin1Char('"');
    return line;
}

std::optional<QString> askClaude(const QString &system, const QString &prompt)
{
    const QString exe = findClaude();
    if (exe.isEmpty())
        return std::nullopt;
    QDir().mkpath(stateDir());
    QProcess proc;
    proc.setWorkingDirectory(stateDir());
    QByteArray stdinData;
    const QString suffix = QFileInfo(exe).suffix().toLower();
    if (suffix == QLatin1String("cmd") || suffix == QLatin1String("bat")) {
        // npm's claude.cmd just runs `node <prefix>\node_modules\@anthropic-ai\claude-code\cli.js %*`.
        // Run node directly when we can find it, so the arguments never pass through cmd.exe.
        const QString dir = QFileInfo(exe).absolutePath();
        const QString cli = dir + QStringLiteral("/node_modules/@anthropic-ai/claude-code/cli.js");
        QString node = dir + QStringLiteral("/node.exe");
        if (!QFileInfo::exists(node))
            node = QStandardPaths::findExecutable(QStringLiteral("node"));
        const QString nativeExe = dir + QStringLiteral("/node_modules/@anthropic-ai/claude-code/bin/claude.exe");
        if (QFileInfo::exists(nativeExe)) {   // packages that ship a native binary behind the shim
            proc.setProgram(nativeExe);
            proc.setArguments(claudeArgs(system, prompt));
        } else if (QFileInfo::exists(cli) && !node.isEmpty()) {
            proc.setProgram(node);
            proc.setArguments(QStringList{cli} + claudeArgs(system, prompt));
        } else {
#ifdef Q_OS_WIN
            // Last resort: go through cmd.exe, with every cmd metacharacter removed
            // from the system prompt and the (untrusted) prompt sent on stdin
            // (`claude -p` reads its prompt from stdin when none is given).
            const auto line = batchCommandLine(exe, claudeFlags(batchSafe(system)));
            if (!line)
                return std::nullopt;
            proc.setProgram(qEnvironmentVariable("ComSpec", QStringLiteral("C:\\Windows\\System32\\cmd.exe")));
            proc.setNativeArguments(*line);
            stdinData = prompt.toUtf8();
#else
            return std::nullopt;
#endif
        }
    } else {
        proc.setProgram(exe);
        proc.setArguments(claudeArgs(system, prompt));
    }
#ifdef Q_OS_WIN
    proc.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= CREATE_NO_WINDOW;   // no console flashing up from the GUI pet
    });
#endif
    QDeadlineTimer deadline(30000);
    proc.start();
    if (!proc.waitForStarted(10000))
        return std::nullopt;
    if (!stdinData.isEmpty())
        proc.write(stdinData);
    proc.closeWriteChannel();   // stdin = EOF, like subprocess.DEVNULL
    if (!proc.waitForFinished(int(qMax<qint64>(1, deadline.remainingTime())))) {
        proc.kill();
        proc.waitForFinished(2000);
        return std::nullopt;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)
        return std::nullopt;
    const QString t = cleanText(QString::fromUtf8(proc.readAllStandardOutput()));
    if (t.isEmpty())
        return std::nullopt;
    return t;
}

QString activeContext()
{
    const std::unique_ptr<Compositor> comp = detectCompositor();
    if (!comp)
        return {};
    const std::optional<ActiveWindow> aw = comp->activeWindow();
    if (!aw || (aw->title.isEmpty() && aw->app.isEmpty()))
        return {};
    return (QStringLiteral("focused window: %1 - %2").arg(aw->app, aw->title)).left(160);
}

// ------------------------------------------------------------------ talk

static QJsonArray arr(const QJsonObject &o, const char *k) { return o.value(QLatin1String(k)).toArray(); }

QJsonObject talk(const QString &raw)
{
    // Payload JSON: trigger, event, silent, allowClaude, pet, name, mood, stats, theme,
    // accessory, message (user text), history (chat). Returns {"text", "source"}.
    QJsonObject p;
    {
        QJsonParseError err{};
        const QJsonDocument d = QJsonDocument::fromJson(raw.toUtf8(), &err);
        if (err.error == QJsonParseError::NoError && d.isObject())
            p = d.object();
    }
    QDir().mkpath(stateDir());
    const QJsonObject cfg = loadJsonObject(configPath());
    QJsonObject mem = loadJsonObject(memoryPath());
    QJsonArray events = arr(mem, "events"), lines = arr(mem, "lines"), autoCalls = arr(mem, "auto");
    const double now = QDateTime::currentMSecsSinceEpoch() / 1000.0;
    const QString trig = p.contains("trigger") ? pyStr(p.value("trigger")) : QStringLiteral("auto");
    const QString pet = orStr({p.value("pet"), cfg.value("pet")}, QStringLiteral("slime"));
    const QString msg = cleanText(pyStr(p.value("message"), QString()), 400);
    const QString event = truthy(p.value("event")) ? pyStr(p.value("event")) : QString();
    if (!event.isEmpty())
        events.append(QJsonObject{{"t", now}, {"text", cleanText(event, 160)}});
    if (!msg.isEmpty())
        events.append(QJsonObject{{"t", now}, {"text", QStringLiteral("my human said: ") + msg}});
    events = tail(events, 20);
    auto store = [&]() {
        mem["events"] = events;
        mem["lines"] = lines;
        mem["auto"] = autoCalls;
        saveJson(memoryPath(), mem);
    };
    if (truthy(p.value("silent"))) {
        store();
        return QJsonObject{{"text", ""}, {"source", "silent"}};
    }

    QString word;
    static const QRegularExpression quoted(QStringLiteral("\"([^\"]+)\""));
    const QRegularExpressionMatch m = quoted.match(event);
    if (m.hasMatch())
        word = m.captured(1);
    QString text, source = QStringLiteral("canned");
    const bool brainOn = !(cfg.value("brain").isBool() && cfg.value("brain").toBool() == false);
    const bool userInitiated = trig == QLatin1String("say") || trig == QLatin1String("chat");
    bool allow = brainOn && (userInitiated || truthy(p.value("allowClaude")));
    if (allow && !userInitiated) {
        const QString level = cfg.contains("chatty") ? pyStr(cfg.value("chatty")) : QStringLiteral("low");
        QJsonArray kept;
        for (const QJsonValue &t : autoCalls)
            if (now - t.toDouble() < 3600)
                kept.append(t);
        autoCalls = kept;
        if (autoCalls.size() >= autoCap(level))
            allow = false;
    }
    if (allow) {
        if (cfg.value("brainContext").isBool() && cfg.value("brainContext").toBool())
            p["context"] = activeContext();
        const QDateTime lt = QDateTime::currentDateTime();
        const auto sp = buildPrompt(p, cfg, QJsonObject{{"events", events}, {"lines", lines}},
                                    msg, p.value("history").toArray(), now, lt.time().hour(), lt.time().minute());
        if (const auto r = askClaude(sp.first, sp.second)) {
            text = *r;
            source = QStringLiteral("claude");
            if (!userInitiated)
                autoCalls.append(now);
        }
    }
    if (text.isEmpty())
        text = canned(pet, trig != QLatin1String("chat") ? trig : QStringLiteral("say"), word);
    lines.append(QJsonObject{{"t", now}, {"text", text}});
    lines = tail(lines, 20);
    store();
    return QJsonObject{{"text", text}, {"source", source}};
}

} // namespace petfeat
