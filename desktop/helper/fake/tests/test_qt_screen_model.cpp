// Unit tests for win/qt_screen_model.h (Qt's Windows screen naming/order and the
// native -> logical pixel mapping). Plain asserts, no QtTest dependency.
#include "win/qt_screen_model.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using namespace qtmodel;

static QList<EnumeratedScreen> enumerate(std::initializer_list<std::pair<const char *, bool>> list)
{
    QList<EnumeratedScreen> out;
    int i = 0;
    for (const auto &p : list) {
        EnumeratedScreen e;
        e.enumIndex = i++;
        e.name = QString::fromLatin1(p.first);
        e.primary = p.second;
        out.append(e);
    }
    return out;
}

static QStringList names(const QList<EnumeratedScreen> &l)
{
    QStringList out;
    for (const auto &e : l)
        out << e.qtName();
    return out;
}

int main()
{
    // ---- scale factors (PassThrough, clamp >= 1)
    CHECK(scaleFactorForDpi(96) == 1.0);
    CHECK(scaleFactorForDpi(120) == 1.25);
    CHECK(scaleFactorForDpi(144) == 1.5);
    CHECK(scaleFactorForDpi(192) == 2.0);
    CHECK(scaleFactorForDpi(72) == 1.0);
    CHECK(scaleFactorForDpi(0) == 1.0);

    // ---- screen geometry: top-left stays native, size scaled
    // 4K at 150% right of a 1080p@100% primary: Qt reports QRect(1920,0 2560x1440).
    CHECK(logicalScreenGeometry(QRect(1920, 0, 3840, 2160), 1.5) == QRect(1920, 0, 2560, 1440));
    CHECK(logicalScreenGeometry(QRect(0, 0, 1920, 1080), 1.0) == QRect(0, 0, 1920, 1080));
    // 175% on 2560x1600 -> 1462.857 -> 1463, 914.29 -> 914
    CHECK(logicalScreenGeometry(QRect(-2560, 0, 2560, 1600), 1.75) == QRect(-2560, 0, 1463, 914));

    // ---- points relative to the screen origin
    const QPoint o(1920, 0);
    CHECK(logicalPoint(QPoint(1920 + 300, 150), o, 1.5) == QPoint(1920 + 200, 100));
    CHECK(logicalPoint(QPoint(1920 + 301, 151), o, 1.5) == QPoint(1920 + 201, 101));   // 200.67 -> 201
    CHECK(logicalPoint(QPoint(-2560 + 7, 7), QPoint(-2560, 0), 2.0) == QPoint(-2560 + 4, 4));  // 3.5 -> 4 (qRound)
    CHECK(logicalRect(QRect(1920 + 300, 150, 1200, 900), o, 1.5) == QRect(1920 + 200, 100, 800, 600));
    // relative-to-monitor value used by helper JSON: logical(x) - logicalScreen.x
    const QRect scr = logicalScreenGeometry(QRect(1920, 0, 3840, 2160), 1.5);
    CHECK(logicalPoint(QPoint(1920 + 3000, 0), o, 1.5).x() - scr.x() == 2000);

    // ---- names and order (monitorEnumCallback)
    CHECK(names(qtScreenList(enumerate({{"DELL U2720Q", false}, {"LG HDR 4K", true}}), true))
          == QStringList({"LG HDR 4K", "DELL U2720Q"}));
    CHECK(names(qtScreenList(enumerate({{"Generic PnP Monitor", true}, {"Generic PnP Monitor", false}}), true))
          == QStringList({"Generic PnP Monitor (1)", "Generic PnP Monitor (2)"}));
    // primary enumerated second: second gets (2), but is listed first
    CHECK(names(qtScreenList(enumerate({{"Dell", false}, {"Dell", true}}), true))
          == QStringList({"Dell (2)", "Dell (1)"}));
    // Qt quirk: only the LAST same-named list entry is consulted -> duplicate "(2)"
    CHECK(names(qtScreenList(enumerate({{"Dell", false}, {"Dell", true}, {"Dell", false}}), true))
          == QStringList({"Dell (2)", "Dell (1)", "Dell (2)"}));
    CHECK(names(qtScreenList(enumerate({{"A", false}, {"A", false}, {"A", false}}), true))
          == QStringList({"A (1)", "A (2)", "A (3)"}));
    // Qt < 6.4: no suffixes
    CHECK(names(qtScreenList(enumerate({{"\\\\.\\DISPLAY1", true}, {"\\\\.\\DISPLAY2", false}}), false))
          == QStringList({"\\\\.\\DISPLAY1", "\\\\.\\DISPLAY2"}));
    // enumIndex survives reordering (maps back to the raw HMONITOR)
    const auto ordered = qtScreenList(enumerate({{"X", false}, {"Y", true}}), true);
    CHECK(ordered[0].enumIndex == 1 && ordered[1].enumIndex == 0);

    // ---- EDID validity as QEdidParser::parse()
    QByteArray edid(128, '\0');
    edid[1] = char(0xff);
    CHECK(qtEdidParses(edid));
    CHECK(!qtEdidParses(edid.left(127)));
    QByteArray bad = edid;
    bad[1] = 0;
    CHECK(!qtEdidParses(bad));
    QByteArray ext = edid + QByteArray(128, '\0');
    ext[128] = 0x40;
    ext[128 + 0x51] = char(0x40 | 46);
    CHECK(!qtEdidParses(ext));
    ext[128 + 0x51] = char(0x40 | 45);
    CHECK(qtEdidParses(ext));
    ext[128 + 0x51] = char(0x80 | 16);
    CHECK(!qtEdidParses(ext));

    if (failures)
        std::fprintf(stderr, "%d failure(s)\n", failures);
    else
        std::puts("test_qt_screen_model: all passed");
    return failures ? 1 : 0;
}
