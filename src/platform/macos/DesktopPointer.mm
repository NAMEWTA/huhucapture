#include "platform/DesktopPointer.h"
#include "platform/macos/MacScreenLayout.h"

#include <CoreGraphics/CoreGraphics.h>

namespace HuhuCapture::Platform {
namespace MacOS {

std::optional<QPoint> cursorPixels(const Layout& layout)
{
    CGEventRef event = CGEventCreate(nullptr);
    if (!event) return {};
    const auto point = CGEventGetLocation(event);
    CFRelease(event);
    return toPixels(layout, {point.x, point.y});
}

bool warpCursor(const Layout& layout, QPoint target)
{
    const auto point = toPoints(layout, target);
    return point && CGWarpMouseCursorPosition({point->x(), point->y()}) == kCGErrorSuccess;
}

} // namespace MacOS

bool requestDesktopPointerMove(QPoint desktopPixels)
{
    return MacOS::warpCursor(MacOS::activeLayout(), desktopPixels);
}
} // namespace HuhuCapture::Platform
