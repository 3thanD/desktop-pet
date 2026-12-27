// detectCompositor(): the fake adapter when PET_FAKE_COMPOSITOR names a JSON fixture
// (any platform, for tests), else the Win32 or macOS adapter, else nullptr.
#include "adapter.h"
#include "fake/fake_compositor.h"
#ifdef Q_OS_WIN
#include "win/win_compositor.h"
#elif defined(Q_OS_MACOS)
#include "mac/mac_compositor.h"
#endif

std::unique_ptr<Compositor> detectCompositor()
{
    const QString fixture = qEnvironmentVariable("PET_FAKE_COMPOSITOR");
    if (!fixture.isEmpty())
        return std::make_unique<FakeCompositor>(fixture);
#ifdef Q_OS_WIN
    return std::make_unique<WinCompositor>();
#elif defined(Q_OS_MACOS)
    return std::make_unique<MacCompositor>();
#else
    return nullptr;
#endif
}
