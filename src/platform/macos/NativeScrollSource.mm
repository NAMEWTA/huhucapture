#include "platform/NativeScrollSource.h"
#include "platform/macos/MacCapture.h"
#include "platform/macos/MacScreenLayout.h"
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <algorithm>

namespace HuhuCapture::Platform {
using namespace std::chrono_literals;

bool MacOS::requestAutomaticScrolling() noexcept
{
    return CGPreflightPostEventAccess() || CGRequestPostEventAccess();
}

namespace {
CGWindowID targetAt(CGPoint point, const Core::CaptureControlSnapshot* controls)
{
    @autoreleasepool {
        NSArray* windows = CFBridgingRelease(CGWindowListCopyWindowInfo(
            kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
        for (NSDictionary* window in windows) {
            if ([window[(__bridge NSString*)kCGWindowAlpha] doubleValue] <= 0) continue;
            CGRect frame;
            if (!CGRectMakeWithDictionaryRepresentation(
                    (__bridge CFDictionaryRef)window[(__bridge NSString*)kCGWindowBounds], &frame) ||
                !CGRectContainsPoint(frame, point)) continue;
            const auto id = [window[(__bridge NSString*)kCGWindowNumber] unsignedIntValue];
            // The first surface is the interactive control panel. Remaining
            // surfaces are full-screen outlines transparent to pointer input.
            if (controls && !controls->surfaces.empty()) {
                if (controls->surfaces.front().nativeId == id) return kCGNullWindowID;
                if (std::any_of(controls->surfaces.begin() + 1, controls->surfaces.end(),
                        [id](const auto& surface) { return surface.nativeId == id; })) continue;
            }
            return id;
        }
        return kCGNullWindowID;
    }
}
} // namespace

struct NativeScrollSource::State {
    QRect selection;
    std::stop_token stop;
    MacOS::Layout layout;
    std::shared_ptr<Core::CaptureControls> controls;
    std::shared_ptr<const Core::CaptureControlSnapshot> snapshot;
    std::unique_ptr<Core::FrameSource> source;
    Core::FrameLease frame;
    CGWindowID target{};
    std::string error;
};

NativeScrollSource::NativeScrollSource(int x, int y, int width, int height, std::stop_token stop,
    std::shared_ptr<Core::CaptureControls> controls) : state_(std::make_unique<State>())
{
    state_->selection = {x, y, width, height};
    state_->stop = stop;
    state_->layout = MacOS::activeLayout();
    Recording::BackendRequest request;
    request.region = {x, y, width, height};
    request.systemAudio = request.microphone = request.cursor = false;
    request.framesPerSecond = 8;
    request.maximumFrameBytes = 512ull * 1024 * 1024;
    if (controls) state_->snapshot = controls->snapshot.load(std::memory_order_acquire);
    state_->controls = controls;
    request.controls = std::move(controls);
    state_->source = MacOS::makeFrameSource(request, {}, stop);
}
NativeScrollSource::~NativeScrollSource() = default;

bool NativeScrollSource::capture()
{
    auto result = state_->source->read(Core::MediaClock::now() + (state_->frame ? 0ms : 5s), state_->stop);
    if (result.status == Core::FrameReadStatus::Frame) {
        state_->frame = std::move(result.frame);
        return true;
    }
    if (result.status == Core::FrameReadStatus::Idle && state_->frame) return true;
    state_->error = result.detail.empty() ? "The macOS scrolling source is unavailable" : std::move(result.detail);
    return false;
}

ScrollInputResult NativeScrollSource::scroll()
{
    if (!CGPreflightPostEventAccess()) return ScrollInputResult::PermissionDenied;
    if (!MacOS::desktopSessionActive() ||
        (state_->controls && state_->controls->snapshot.load(std::memory_order_acquire) != state_->snapshot) ||
        MacOS::activeLayout() != state_->layout) {
        state_->error = "The macOS display layout changed";
        return ScrollInputResult::Failed;
    }
    auto* pointer = CGEventCreate(nullptr);
    if (!pointer) { state_->error = "Cannot locate the macOS pointer"; return ScrollInputResult::Failed; }
    const auto location = CGEventGetLocation(pointer);
    CFRelease(pointer);
    const auto position = MacOS::toPixels(state_->layout, {location.x, location.y});
    if (!position || !state_->selection.contains(*position)) return ScrollInputResult::PointerOutsideTarget;
    const auto target = targetAt(location, state_->snapshot.get());
    if (target == kCGNullWindowID || (state_->target && state_->target != target))
        return ScrollInputResult::PointerOutsideTarget;
    state_->target = target;
    auto* wheel = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitLine, 1, -1);
    if (!wheel) { state_->error = "Cannot create a macOS wheel event"; return ScrollInputResult::Failed; }
    CGEventSetLocation(wheel, location);
    if (!state_->stop.stop_requested()) CGEventPost(kCGHIDEventTap, wheel);
    CFRelease(wheel);
    return ScrollInputResult::Scrolled;
}

std::span<const std::uint8_t> NativeScrollSource::pixels() const noexcept
{ return state_->frame ? state_->frame.plane(0) : std::span<const std::uint8_t>{}; }
const std::string& NativeScrollSource::error() const noexcept { return state_->error; }

} // namespace HuhuCapture::Platform
