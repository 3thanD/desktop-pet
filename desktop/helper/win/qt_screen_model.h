// Platform-independent model of how Qt's Windows platform plugin names and orders
// screens and maps native (physical) pixels to Qt's logical desktop. Pure functions,
// unit-tested on Linux (fake/tests/test_qt_screen_model.cpp); used by win_compositor.cpp.
//
// Sources (qtbase): src/plugins/platforms/windows/qwindowsscreen.cpp (monitorData,
// monitorEnumCallback, QWindowsScreen::name) and src/gui/kernel/qhighdpiscaling.cpp /
// qhighdpiscaling_p.h (scaleAndOrigin, fromNativeScreenGeometry, scale()).
// See win/README.md for the reasoning and limits.
#pragma once
#include <QByteArray>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QtGlobal>
#include <algorithm>
#include <optional>

namespace qtmodel {

// QHighDpiScaling::rawScaleFactor() for the Windows plugin = effective monitor DPI / 96;
// roundScaleFactor() with Qt 6's default PassThrough policy keeps it, then clamps to >= 1.
inline double scaleFactorForDpi(int dpi)
{
    if (dpi <= 0)
        dpi = 96;
    return std::max(1.0, double(dpi) / 96.0);
}

// QHighDpi::fromNativeScreenGeometry(): the top-left keeps its NATIVE position, only the
// size is scaled (QSize * qreal rounds each component with qRound).
inline QRect logicalScreenGeometry(const QRect &native, double factor)
{
    const double c = 1.0 / factor;
    return QRect(native.topLeft(), QSize(qRound(native.width() * c), qRound(native.height() * c)));
}

// QHighDpi::fromNativeGlobalPosition() / fromNativeWindowGeometry() for a top-level:
// (p - origin) * (1/factor) + origin, origin = the screen's native top-left.
inline QPoint logicalPoint(const QPoint &native, const QPoint &screenOrigin, double factor)
{
    const double c = 1.0 / factor;
    const QPoint d = native - screenOrigin;
    return QPoint(qRound(d.x() * c), qRound(d.y() * c)) + screenOrigin;
}

inline QSize logicalSize(const QSize &native, double factor)
{
    const double c = 1.0 / factor;
    return QSize(qRound(native.width() * c), qRound(native.height() * c));
}

inline QRect logicalRect(const QRect &native, const QPoint &screenOrigin, double factor)
{
    return QRect(logicalPoint(native.topLeft(), screenOrigin, factor), logicalSize(native.size(), factor));
}

// One monitor as EnumDisplayMonitors returned it, with the base name Qt computed for it
// (friendly name, or szDevice as fallback).
struct EnumeratedScreen {
    int enumIndex = 0;       // position in EnumDisplayMonitors order
    QString name;            // QWindowsScreenData::name
    bool primary = false;
    std::optional<int> deviceIndex;
    QString qtName() const   // QWindowsScreen::name()
    {
        return deviceIndex ? QStringLiteral("%1 (%2)").arg(name).arg(*deviceIndex) : name;
    }
};

// monitorEnumCallback(): builds Qt's screen list (primary prepended, others appended)
// and assigns " (N)" suffixes to duplicate names exactly like Qt >= 6.4, including its
// quirk of looking only at the LAST list entry with the same name. QGuiApplication's
// screens() keep this order. `dedupe` = false models Qt < 6.4 (no suffixes).
inline QList<EnumeratedScreen> qtScreenList(const QList<EnumeratedScreen> &enumerated, bool dedupe)
{
    QList<EnumeratedScreen> result;
    for (EnumeratedScreen data : enumerated) {
        if (dedupe) {
            for (auto it = result.rbegin(); it != result.rend(); ++it) {
                if (it->name != data.name)
                    continue;
                int previousIndex = 1;
                if (it->deviceIndex)
                    previousIndex = *it->deviceIndex;
                else
                    it->deviceIndex = 1;
                data.deviceIndex = previousIndex + 1;
                break;
            }
        }
        if (data.primary)
            result.prepend(data);
        else
            result.append(data);
    }
    return result;
}

// QEdidParser::parse() (qtbase src/gui/util/qedidparser.cpp) return conditions.
inline bool qtEdidParses(const QByteArray &blob)
{
    const auto *data = reinterpret_cast<const unsigned char *>(blob.constData());
    const qsizetype length = blob.size();
    if (length < 128)
        return false;
    if (data[0] != 0x00 || data[1] != 0xff)
        return false;
    for (qsizetype i = 1; i < length / 128; ++i) {
        if (data[i * 128] != 0x40)   // DI-EXT block
            continue;
        if (i * 128 + 0x51 >= length)
            continue;
        const unsigned char desc = data[i * 128 + 0x51];
        const unsigned char len = desc & 0x3f;
        if ((desc & 0xc0) == 0x40 && len > 45)
            return false;
        if ((desc & 0xc0) == 0x80 && len > 15)
            return false;
    }
    return true;
}

}  // namespace qtmodel
