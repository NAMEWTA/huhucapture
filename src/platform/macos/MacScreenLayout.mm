#include "platform/macos/MacScreenLayout.h"
#include "platform/macos/MacCapture.h"

#include <CoreGraphics/CoreGraphics.h>

namespace HuhuCapture::Platform::MacOS {

bool desktopSessionActive() noexcept
{
    auto session = CGSessionCopyCurrentDictionary();
    if (!session) return false;
    const bool active = CFDictionaryGetValue(session, kCGSessionOnConsoleKey) == kCFBooleanTrue &&
        CFDictionaryGetValue(session, kCGSessionLoginDoneKey) == kCFBooleanTrue;
    CFRelease(session);
    return active && !CGDisplayIsAsleep(CGMainDisplayID());
}

Layout activeLayout()
{
    CGDirectDisplayID ids[64];
    uint32_t count{};
    if (CGGetActiveDisplayList(std::size(ids), ids, &count) != kCGErrorSuccess) return {};
    Layout result;
    for (uint32_t i = 0; i < count; ++i) {
        const auto id = ids[i];
        if (CGDisplayMirrorsDisplay(id) != kCGNullDirectDisplay) continue;
        const auto bounds = CGDisplayBounds(id);
        const auto mode = CGDisplayCopyDisplayMode(id);
        if (!mode) return {};
        const auto width = CGDisplayModeGetWidth(mode);
        const auto backing = CGDisplayModeGetPixelWidth(mode);
        CGDisplayModeRelease(mode);
        if (!width || backing % width) return {};
        Screen screen;
        screen.id = id;
        screen.points = QRectF::fromCGRect(bounds).toRect();
        screen.scale = static_cast<int>(backing / width);
        // Quartz reports clockwise degrees. Captured pixels are already upright.
        switch (qRound(CGDisplayRotation(id))) {
        case 0: break;
        case 90: screen.rotation = Core::FrameTransform::Rotate270; break;
        case 180: screen.rotation = Core::FrameTransform::Rotate180; break;
        case 270: screen.rotation = Core::FrameTransform::Rotate90; break;
        default: return {};
        }
        result.push_back(screen);
    }
    if (!arrange(result)) return {};
    return result;
}

} // namespace HuhuCapture::Platform::MacOS
