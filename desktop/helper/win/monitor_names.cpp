// Reproduces QWindowsScreenData::name as computed by qtbase's qwindowsscreen.cpp
// (monitorData / getPathInfo / setMonitorDataFromSetupApi) for the Qt version we are
// built against, so the helper's monitor names equal QScreen::name() in DesktopPet.exe
// (same Qt, deployed side by side). Duplicate-name " (N)" suffixes and screen order are
// applied afterwards by qtmodel::qtScreenList().
//
//   Qt <= 6.3 : szDevice ("\\.\DISPLAY1")
//   Qt 6.4    : monitorFriendlyDeviceName of the first active DisplayConfig path whose
//               source GDI name equals szDevice; szDevice if empty
//   Qt >= 6.5 : friendly names of ALL matching paths (clone group) joined with "|", each
//               included only if its EDID can be read from the registry via SetupAPI and
//               passes QEdidParser::parse()'s checks; szDevice if none
#include "monitor_names.h"
#include "qt_screen_model.h"

#include <QByteArray>
#include <QStringList>
#include <QtGlobal>
#include <memory>
#include <vector>

#include <setupapi.h>

namespace {

[[maybe_unused]] std::vector<DISPLAYCONFIG_PATH_INFO> matchingPaths(const MONITORINFOEXW &info)
{
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    LONG result;
    UINT32 numPaths = 0, numModes = 0;
    do {
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &numPaths, &numModes) != ERROR_SUCCESS)
            return {};
        paths.resize(numPaths);
        modes.resize(numModes);
        result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &numPaths, paths.data(), &numModes, modes.data(), nullptr);
    } while (result == ERROR_INSUFFICIENT_BUFFER);
    if (result != ERROR_SUCCESS)
        return {};
    paths.resize(numPaths);

    std::vector<DISPLAYCONFIG_PATH_INFO> out;
    for (const DISPLAYCONFIG_PATH_INFO &p : paths) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src = {};
        src.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        src.header.size = sizeof(src);
        src.header.adapterId = p.sourceInfo.adapterId;
        src.header.id = p.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&src.header) == ERROR_SUCCESS
            && wcscmp(info.szDevice, src.viewGdiDeviceName) == 0)
            out.push_back(p);
    }
    return out;
}

[[maybe_unused]] bool targetName(const DISPLAYCONFIG_PATH_INFO &p, DISPLAYCONFIG_TARGET_DEVICE_NAME *name)
{
    *name = {};
    name->header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
    name->header.size = sizeof(*name);
    name->header.adapterId = p.targetInfo.adapterId;
    name->header.id = p.targetInfo.id;
    return DisplayConfigGetDeviceInfo(&name->header) == ERROR_SUCCESS;
}

}  // namespace

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
namespace {
// One clone-group member's friendly name, only if Qt would also have read its EDID.
bool edidReadable(const wchar_t *monitorDevicePath)
{
    static const GUID kMonitorInterface = {0xe6f07b5f, 0xee97, 0x4a90, {0xb0, 0x76, 0x33, 0xf5, 0x7b, 0xf4, 0xea, 0xa7}};
    HDEVINFO devInfo = SetupDiGetClassDevsW(&kMonitorInterface, nullptr, nullptr, DIGCF_DEVICEINTERFACE);
    if (devInfo == INVALID_HANDLE_VALUE)
        return false;
    bool ok = false;
    do {
        SP_DEVICE_INTERFACE_DATA ifData{};
        ifData.cbSize = sizeof(ifData);
        if (!SetupDiOpenDeviceInterfaceW(devInfo, monitorDevicePath, DIODI_NO_ADD, &ifData))
            break;
        DWORD required = 0;
        if (SetupDiGetDeviceInterfaceDetailW(devInfo, &ifData, nullptr, 0, &required, nullptr)
            || GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            break;
        std::unique_ptr<unsigned char[]> storage(new unsigned char[required]);
        auto *detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W *>(storage.get());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        SP_DEVINFO_DATA devData{};
        devData.cbSize = sizeof(devData);
        if (!SetupDiGetDeviceInterfaceDetailW(devInfo, &ifData, detail, required, nullptr, &devData))
            break;
        HKEY key = SetupDiOpenDevRegKey(devInfo, &devData, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (key == reinterpret_cast<HKEY>(INVALID_HANDLE_VALUE))
            break;
        DWORD size = 0;
        if (RegQueryValueExW(key, L"EDID", nullptr, nullptr, nullptr, &size) == ERROR_SUCCESS) {
            QByteArray edid(qsizetype(size), '\0');
            if (RegQueryValueExW(key, L"EDID", nullptr, nullptr,
                                 reinterpret_cast<unsigned char *>(edid.data()), &size) == ERROR_SUCCESS)
                ok = qtmodel::qtEdidParses(edid);
        }
        RegCloseKey(key);
    } while (false);
    SetupDiDestroyDeviceInfoList(devInfo);
    return ok;
}
}  // namespace
#endif

QString qtBaseScreenName(const MONITORINFOEXW &info)
{
    const QString deviceName = QString::fromWCharArray(info.szDevice);
    QString name;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QStringList names;
    for (const DISPLAYCONFIG_PATH_INFO &p : matchingPaths(info)) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME tn;
        if (!targetName(p, &tn))
            continue;
        if (!edidReadable(tn.monitorDevicePath))
            continue;
        names << QString::fromWCharArray(tn.monitorFriendlyDeviceName);
    }
    name = names.join(QLatin1Char('|'));
#elif QT_VERSION >= QT_VERSION_CHECK(6, 4, 0)
    const auto paths = matchingPaths(info);
    if (!paths.empty()) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME tn;
        if (targetName(paths.front(), &tn))
            name = QString::fromWCharArray(tn.monitorFriendlyDeviceName);
    }
#endif
    if (name.isEmpty())
        name = deviceName;
    return name;
}
