#include "platform/macos/MacCapture.h"
#include "platform/macos/MacScreenLayout.h"
#include "recording/PlatformRecording.h"

#include <QtGui/qscreen_platform.h>
#import <AppKit/AppKit.h>

namespace HuhuCapture::Platform {
namespace MacOS {

std::uintptr_t displayId(QScreen* screen) noexcept
{
    auto* cocoa = screen ? screen->nativeInterface<QNativeInterface::QCocoaScreen>() : nullptr;
    return cocoa ? [cocoa->nativeScreen().deviceDescription[@"NSScreenNumber"] unsignedIntValue] : 0;
}

std::uintptr_t windowId(std::uintptr_t nativeView) noexcept
{
    NSView* view = (__bridge NSView*)reinterpret_cast<void*>(nativeView);
    const auto number = view.window.windowNumber;
    return number > 0 ? static_cast<std::uintptr_t>(number) : 0;
}

bool screenCaptureAuthorized() noexcept { return CGPreflightScreenCaptureAccess(); }

} // namespace MacOS

struct ScreenCaptureBackend::State {
    std::stop_token lifetime;
    MacOS::Layout layout;
};
ScreenCaptureBackend::ScreenCaptureBackend(std::stop_token lifetime) : state_(std::make_unique<State>())
{ state_->lifetime = lifetime; }
ScreenCaptureBackend::~ScreenCaptureBackend() = default;

Capture::Failure ScreenCaptureBackend::initialize()
{
    if (state_->lifetime.stop_requested()) return {Capture::Failure::Code::Cancelled, 0, {}};
    state_->layout = MacOS::activeLayout();
    if (state_->layout.isEmpty())
        return {Capture::Failure::Code::Unavailable, 0, QStringLiteral("The macOS display layout is unavailable")};
    return {};
}

bool ScreenCaptureBackend::requiresPortal() const noexcept { return false; }
bool ScreenCaptureBackend::supportsAutomaticScroll() const noexcept { return CGPreflightPostEventAccess(); }
NativeScreenshot ScreenCaptureBackend::capture(std::stop_token stop)
{
    std::stop_source cancel;
    std::stop_callback lifetime(state_->lifetime, [&] { cancel.request_stop(); });
    std::stop_callback request(stop, [&] { cancel.request_stop(); });
    return MacOS::takeScreenshot(cancel.get_token());
}

Capture::Failure ScreenCaptureBackend::moveCursor(const CaptureDesktop& expected, QPoint target,
    QPoint& actual, std::stop_token stop)
{
    using Code = Capture::Failure::Code;
    if (stop.stop_requested() || state_->lifetime.stop_requested()) return {Code::Cancelled, 0, {}};
    const auto current = MacOS::activeLayout();
    if (state_->layout != current || current.size() != expected.displays.size())
        return {Code::SourceChanged, 0, QStringLiteral("The macOS display layout changed")};
    for (const auto& s : current) {
        if (std::none_of(expected.displays.begin(), expected.displays.end(), [&](const auto& d) {
                return d.nativeId == s.id && d.pixels == s.pixels && d.rotation == s.rotation;
            })) return {Code::SourceChanged, 0, QStringLiteral("The macOS display changed")};
    }
    if (!MacOS::warpCursor(current, target))
        return {Code::Platform, 0, QStringLiteral("Cannot move the macOS pointer")};
    const auto position = MacOS::cursorPixels(current);
    if (!position) return {Code::Platform, 0, QStringLiteral("Cannot locate the macOS pointer")};
    actual = *position;
    return {};
}
} // namespace HuhuCapture::Platform

namespace HuhuCapture::Recording {
ControlsExclusion excludeControlsFromCapture(std::uintptr_t nativeWindow)
{
    // Capability only. The worker resolves each actual window ID against
    // SCShareableContent before admitting a single frame.
    return Platform::MacOS::windowId(nativeWindow) ? ControlsExclusion::Excluded : ControlsExclusion::Failed;
}
} // namespace HuhuCapture::Recording
