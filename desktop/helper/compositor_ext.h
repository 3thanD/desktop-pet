// Optional adapter extensions (owned by the helper core, not frozen).
// Adapters may also inherit from CompositorExt; main.cpp uses dynamic_cast and
// falls back to generic logic when an adapter does not implement it.
#pragma once
#include <optional>

class CompositorExt {
public:
    virtual ~CompositorExt() = default;
    // Is the foreground window fullscreen on the focused monitor?
    // nullopt = unknown (the core then derives it from listWindows()).
    virtual std::optional<bool> foregroundFullscreen() const = 0;
};
