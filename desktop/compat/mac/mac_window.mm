#include "mac_window.h"

#include <QPointF>
#include <QWindow>
#import <AppKit/AppKit.h>

static NSWindow *nativeWindow(QWindow *w)
{
    if (!w || !w->handle())
        return nil;
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(w->winId());
    return view.window;
}

void macwindow::configure(QWindow *w, bool noFocus)
{
    NSWindow *n = nativeWindow(w);
    if (!n)
        return;
    n.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces
        | NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle;
    // Qt::Tool windows are panels, which disappear when another app is active by default.
    n.hidesOnDeactivate = NO;
    if ([n isKindOfClass:[NSPanel class]]) {
        if (!(n.styleMask & NSWindowStyleMaskNonactivatingPanel))
            n.styleMask |= NSWindowStyleMaskNonactivatingPanel;
        ((NSPanel *)n).becomesKeyOnlyIfNeeded = noFocus;
    }
    n.hasShadow = NO;
    n.animationBehavior = NSWindowAnimationBehaviorNone;
}

void macwindow::updateInput(QWindow *w, const QRect &input, bool everywhere)
{
    NSWindow *n = nativeWindow(w);
    if (!n)
        return;
    // Never let go in the middle of a drag: the pet can be picked up and carried around.
    if (NSEvent.pressedMouseButtons != 0 && !n.ignoresMouseEvents)
        return;
    bool take = everywhere;
    if (!take && !input.isEmpty()) {
        const NSPoint m = NSEvent.mouseLocation;   // bottom-left origin, like NSWindow.frame
        const NSRect f = n.frame;
        const QPointF p(m.x - f.origin.x, NSMaxY(f) - m.y);
        take = QRectF(input).contains(p);
    }
    // Assigned even when unchanged: until it is set explicitly, macOS lets clicks fall
    // through transparent pixels, which would break the menu's click-outside catcher.
    n.ignoresMouseEvents = !take;
}
