#include "uia_logic.h"
#include "winfo.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace petterm;

static PhysRect rectOf(const QJsonValue &v)
{
    const QJsonArray a = v.toArray();
    PhysRect r;
    if (a.size() == 4) { r.l = a[0].toDouble(); r.t = a[1].toDouble(); r.r = r.l + a[2].toDouble(); r.b = r.t + a[3].toDouble(); }
    return r;
}

static UiaInput load(const char *name)
{
    QFile f(QStringLiteral(PET_TERM_FIXTURES "/") + QLatin1String(name));
    f.open(QIODevice::ReadOnly);
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    UiaInput in;
    in.text = o.value(QStringLiteral("text")).toString();
    for (const QJsonValue &l : o.value(QStringLiteral("lines")).toArray())
        in.lines << rectOf(l);
    in.haveCell = o.contains(QStringLiteral("cell"));
    if (in.haveCell) in.cell = rectOf(o.value(QStringLiteral("cell")));
    in.element = rectOf(o.value(QStringLiteral("element")));
    return in;
}

class TestUiaLogic : public QObject {
    Q_OBJECT
private slots:
    void windowsTerminalExactCell()
    {
        const UiaGrid g = uiaToGrid(load("wt_snapshot.json"));
        QVERIFY2(g.ok, qPrintable(g.error));
        QCOMPARE(g.cw, 9.0);
        QCOMPARE(g.ch, 19.0);
        QCOMPARE(g.ox, 216.0);
        QCOMPARE(g.oy, 148.0);
        QCOMPARE(g.rows, 3);
        QCOMPARE(g.cols, 80);
        QCOMPARE(g.cells.size(), 3);
        QCOMPARE(g.cells.at(0), QStringLiteral("PS C:\\Users\\friend> dir"));
        QCOMPARE(g.cells.at(1), QString());
        QVERIFY(g.cells.at(2).contains(QStringLiteral("Directory")));
    }
    void conhostWithoutCellRect()
    {
        const UiaGrid g = uiaToGrid(load("conhost_snapshot.json"));
        QVERIFY2(g.ok, qPrintable(g.error));
        QCOMPARE(g.cw, 8.0);
        QCOMPARE(g.ch, 16.0);
        QCOMPARE(g.ox, 1.0);
        QCOMPARE(g.oy, 31.0);
        QCOMPARE(g.rows, 4);
        QCOMPARE(g.cols, 120);   // from the element, rects stop at the last glyph
        QCOMPARE(g.cells.at(3), QStringLiteral("C:\\>"));
    }
    void wideFirstCellHalvesWidth()
    {
        UiaInput in;
        in.text = QString::fromUtf8("\xE6\x97\xA5" "abc\r\n");
        in.haveCell = true;
        in.cell.l = 10; in.cell.t = 20; in.cell.r = 28; in.cell.b = 39;   // 18px = 2 cells
        PhysRect line; line.l = 10; line.t = 20; line.r = 10 + 9 * 40; line.b = 39;
        in.lines << line;
        const UiaGrid g = uiaToGrid(in);
        QVERIFY(g.ok);
        QCOMPARE(g.cw, 9.0);
        QCOMPARE(g.cols, 40);
        QCOMPARE(g.cells.at(0).indexOf(QLatin1Char('a')), 2);
    }
    void garbageIsRejected()
    {
        UiaInput in;
        in.text = QStringLiteral("x");
        QVERIFY(!uiaToGrid(in).ok);
    }
    void geometryPicksMatchingFrame()
    {
        // Logical window 800x600 at 150%: DWM frame is 1200x900, GetWindowRect adds 7px
        // invisible borders on 3 sides.
        Window w; w.x = 100; w.y = 100; w.w = 800; w.h = 600;
        PhysRect dwm; dwm.l = 150; dwm.t = 150; dwm.r = 1350; dwm.b = 1050;
        PhysRect outer; outer.l = 143; outer.t = 150; outer.r = 1357; outer.b = 1057;
        PhysRect client; client.l = 151; client.t = 196; client.r = 1349; client.b = 1049;
        WindowGeometry g = resolveGeometry(w, 1.5, outer, dwm, client);
        QVERIFY(g.ok);
        QCOMPARE(g.frame.l, 150.0);
        QCOMPARE(g.scale, 1.5);
        QCOMPARE(g.relX(216 * 1.5 + 150), 216.0);
        // If the compositor adapter used GetWindowRect instead, that one wins.
        Window w2 = w; w2.w = 1214 / 1.5; w2.h = 907 / 1.5;
        g = resolveGeometry(w2, 1.5, outer, dwm, client);
        QCOMPARE(g.frame.l, 143.0);
        QVERIFY(qAbs(g.scale - 1.5) < 0.01);   // logical sizes are ints
    }
    void hwndParsing()
    {
        quintptr h = 0;
        QVERIFY(parseHwnd(QStringLiteral("0x1a2b3c"), &h));
        QCOMPARE(h, quintptr(0x1a2b3c));
        QVERIFY(parseHwnd(QStringLiteral("123"), &h));
        QVERIFY(!parseHwnd(QStringLiteral("nope"), &h));
    }
};

QTEST_APPLESS_MAIN(TestUiaLogic)
#include "test_uia_logic.moc"
