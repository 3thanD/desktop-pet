// The NSWindow behaviour Qt has no portable switch for. See mac_window.mm.
#pragma once
#include <QRect>
class QWindow;

namespace macwindow {
// Float above apps on every Space, but never over a full-screen app. Call after every show or
// flag change, because Qt recreates or resets parts of the native window.
// `noFocus` windows never take the keyboard or bring the pet's app to the front.
void configure(QWindow *w, bool noFocus);
// Mouse input: only inside `input` (window coordinates), or nowhere when it is empty.
// `everywhere` takes input over the whole window, transparent parts included.
void updateInput(QWindow *w, const QRect &input, bool everywhere);
}
