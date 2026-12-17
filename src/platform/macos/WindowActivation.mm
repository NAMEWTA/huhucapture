#import <AppKit/AppKit.h>

#include "platform/WindowActivation.h"
#include "platform/macos/WindowActivation.h"

#include <QGuiApplication>
#include <QPointer>
#include <QThread>
#include <QWindow>

namespace HuhuCapture::Platform {
namespace {

NSWindow* nativeWindow(QWindow* window)
{
    if (![NSThread isMainThread] || !qGuiApp || QGuiApplication::platformName() != QStringLiteral("cocoa") ||
        !window || window->thread() != QThread::currentThread() || !window->handle() || !window->isTopLevel())
        return nil;
    NSView* view = (__bridge NSView*)reinterpret_cast<void*>(window->winId());
    return view.window;
}

} // namespace

void MacOS::prepareCaptureOverlay(QWindow* window)
{
    NSWindow* native = nativeWindow(window);
    if (!native) return;
    // Keep per-screen snapshots on the existing Spaces, including a full
    // screen application. A native full-screen transition creates a new Space.
    native.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
        NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorStationary |
        NSWindowCollectionBehaviorIgnoresCycle;
    native.level = NSScreenSaverWindowLevel;
    native.hidesOnDeactivate = NO;
    native.hasShadow = NO;
    native.animationBehavior = NSWindowAnimationBehaviorNone;
}

void MacOS::activateCaptureWindow(QWindow* window)
{
    NSWindow* native = nativeWindow(window);
    if (!native || !window->isVisible() || window->flags().testFlag(Qt::WindowDoesNotAcceptFocus))
        return;
    const QPointer<QWindow> life(window);
    [NSApp activate];
    if (life && life->isVisible() && native.canBecomeKeyWindow) [native makeKeyAndOrderFront:nil];
}

ActivationTokenResult applyActivationToken(QWindow*, const QString&)
{
    return ActivationTokenResult::NotNeeded;
}

} // namespace HuhuCapture::Platform
