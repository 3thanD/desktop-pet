// Registers the Quickshell compat QML modules (Quickshell, Quickshell.Io,
// Quickshell.Wayland). Call registerTypes() after the QGuiApplication exists and
// before loading QML; installImageProvider() for each engine.
#pragma once

class QQmlEngine;

namespace QuickshellCompat {
void registerTypes();
void installImageProvider(QQmlEngine *engine);
}
