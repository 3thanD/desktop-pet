// detectCompositor(): the fake adapter when PET_FAKE_COMPOSITOR names a JSON fixture
// (any platform, for tests), else the Win32 adapter on Windows, else nullptr.
#include "adapter.h"
#include "fake/fake_compositor.h"
#ifdef Q_OS_WIN
#include "win/win_compositor.h"
#endif

std::unique_ptr<Compositor> detectCompositor()
{
    const QString fixture = qEnvironmentVariable("PET_FAKE_COMPOSITOR");
    if (!fixture.isEmpty())
        return std::make_unique<FakeCompositor>(fixture);
#ifdef Q_OS_WIN
    return std::make_unique<WinCompositor>();
#else
    return nullptr;
#endif
}
