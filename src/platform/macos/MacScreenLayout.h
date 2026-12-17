#pragma once

#include "platform/ScreenCaptureBackend.h"

#include <QPointF>
#include <algorithm>
#include <optional>
#include <utility>

namespace HuhuCapture::Platform::MacOS {

// Both coordinate systems are top-left, y-down. Preserve each display's
// backing pixels, even if two displays have different point-to-pixel scales.
// Gaps between displays do not belong to either display.
struct Screen {
    quintptr id{};
    QRect points;
    int scale{};
    Core::FrameTransform rotation{};
    QRect pixels;
    bool operator==(const Screen&) const = default;
};
using Layout = QVector<Screen>;

inline bool arrange(Layout& screens)
{
    if (screens.isEmpty() || screens.size() > 64) return false;
    for (auto& s : screens) {
        if (!s.id || s.scale < 1 || s.scale > 4 || s.points.isEmpty() ||
            s.points.width() > 32768 || s.points.height() > 32768 ||
            s.points.x() < -131072 || s.points.x() > 131072 ||
            s.points.y() < -131072 || s.points.y() > 131072) return false;
        s.pixels = QRect(QPoint{}, s.points.size() * s.scale);
    }
    // Resolve each axis independently. Preserve a shared edge when arranging
    // adjacent screens, and never overlap screens separated on either axis.
    for (bool vertical : {false, true}) {
        const auto start = [vertical](QRect rect) { return vertical ? rect.y() : rect.x(); };
        const auto extent = [vertical](QRect rect) { return vertical ? rect.height() : rect.width(); };
        std::sort(screens.begin(), screens.end(), [&](const Screen& a, const Screen& b) {
            return std::pair(start(a.points), a.id) < std::pair(start(b.points), b.id);
        });
        int zero{};
        for (auto& current : screens) {
            int pos{};
            const int anchor = start(current.points);
            for (const auto& other : std::as_const(screens)) {
                if (&other == &current) break;
                const int distance = anchor - start(other.points);
                const int gap = distance - extent(other.points);
                const int offset = gap >= 0 ? extent(other.pixels) + gap : distance * other.scale;
                pos = std::max(pos, start(other.pixels) + offset);
            }
            if (vertical) current.pixels.moveTop(pos);
            else current.pixels.moveLeft(pos);
            if (!anchor) zero = pos;
        }
        for (auto& s : screens) s.pixels.translate(vertical ? 0 : -zero, vertical ? -zero : 0);
    }
    std::sort(screens.begin(), screens.end(), [](auto& a, auto& b) { return a.id < b.id; });
    for (const auto& screen : std::as_const(screens)) {
        for (const auto& other : std::as_const(screens)) {
            if (&screen == &other) break;
            if (screen.id == other.id || screen.points.intersects(other.points) ||
                screen.pixels.intersects(other.pixels)) return false;
        }
    }
    return true;
}

inline std::optional<QPoint> toPixels(const Layout& screens, QPointF point)
{
    for (const auto& s : screens) {
        const auto local = (point - s.points.topLeft()) * s.scale;
        if (local.x() >= 0 && local.x() < s.pixels.width() && local.y() >= 0 && local.y() < s.pixels.height())
            return s.pixels.topLeft() + QPoint(qFloor(local.x()), qFloor(local.y()));
    }
    return {};
}

inline std::optional<QPointF> toPoints(const Layout& screens, QPoint pixel)
{
    for (const auto& s : screens)
        if (s.pixels.contains(pixel))
            return s.points.topLeft() + QPointF(pixel - s.pixels.topLeft()) / s.scale;
    return {};
}

Layout activeLayout();
std::optional<QPoint> cursorPixels(const Layout& layout);
bool warpCursor(const Layout& layout, QPoint target);
NativeScreenshot takeScreenshot(std::stop_token stop);

} // namespace HuhuCapture::Platform::MacOS
