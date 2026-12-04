#include "ui/qt/CapturePlacement.h"

#include <QApplication>
#include <QLayout>
#include <QThread>
#include <QWidget>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace HuhuCapture::UI::Qt {
namespace {

bool desktopSelection(const Capture::ActionRequest& request)
{
    return qApp && QThread::currentThread() == qApp->thread() &&
        request.coordinates == Capture::CoordinateSpace::DesktopPixels && request.desktopRect &&
        !request.sourceRect.isEmpty() && request.desktopRect->size() == request.sourceRect.size();
}
bool current(const Capture::ScreenBinding& binding)
{
    return binding.screen && binding.screen->name() == binding.screenName &&
        binding.screenDevicePixelRatio == binding.screen->devicePixelRatio() &&
        binding.logicalGeometry == QRectF(binding.screen->geometry()) &&
        binding.logicalWorkArea == QRectF(binding.screen->availableGeometry()) &&
        !binding.logicalWorkArea.isEmpty() && !binding.sourcePixels.isEmpty() &&
        std::isfinite(binding.pixelsPerDipX) && binding.pixelsPerDipX > 0 &&
        std::isfinite(binding.pixelsPerDipY) && binding.pixelsPerDipY > 0;
}
std::optional<QRectF> logicalSelection(const Capture::ScreenBinding& binding, QRect source)
{
    const auto origin = binding.logicalGeometry.topLeft();
    const auto first = origin + Capture::screenLocalFromSource(binding, source.topLeft());
    const auto end = origin + Capture::screenLocalFromSource(binding,
        QPointF(qreal(source.x()) + source.width(), qreal(source.y()) + source.height()));
    const auto roundable = [](qreal value) {
        return value >= qreal(std::numeric_limits<int>::min()) && value <= qreal(std::numeric_limits<int>::max());
    };
    if (!roundable(first.x()) || !roundable(first.y()) || !roundable(end.x()) || !roundable(end.y()) ||
        end.x() <= first.x() || end.y() <= first.y()) return {};
    return QRectF(first, end);
}

// Shared by the initial panels and the live capture exclusion fallback. Only
// inward rounding is allowed, so none of the integer areas crosses the gap.
void appendOutsideAreas(QVector<QRect>& result, QRectF available, QRectF selection)
{
    const auto work = available.adjusted(4, 4, -4, -4);
    if (work.isEmpty()) return;
    const auto blocked = selection.adjusted(-8, -8, 8, 8).intersected(work);
    const auto spaces = blocked.isEmpty() ? std::array<QRectF, 4>{work, {}, {}, {}} : std::array<QRectF, 4>{
        QRectF(work.left(), work.top(), work.width(), blocked.top() - work.top()),
        QRectF(work.left(), blocked.bottom(), work.width(), work.bottom() - blocked.bottom()),
        QRectF(work.left(), work.top(), blocked.left() - work.left(), work.height()),
        QRectF(blocked.right(), work.top(), work.right() - blocked.right(), work.height())};
    for (const auto& space : spaces) {
        if (space.isEmpty()) continue;
        const int left = static_cast<int>(std::ceil(space.left())), top = static_cast<int>(std::ceil(space.top()));
        const QRect area(left, top, static_cast<int>(std::floor(space.right())) - left,
            static_cast<int>(std::floor(space.bottom())) - top);
        if (!area.isEmpty()) result.push_back(area);
    }
}
QPoint clampedPosition(QRect area, QSize size, QPoint desired)
{
    return {(std::clamp)(desired.x(), area.left(), (std::max)(area.left(), area.right() - size.width() + 1)),
        (std::clamp)(desired.y(), area.top(), (std::max)(area.top(), area.bottom() - size.height() + 1))};
}
}

QScreen* CaptureAnchor::currentScreen() const
{
    return current(binding) ? binding.screen.data() : nullptr;
}

std::optional<CaptureAnchor> captureAnchor(const Capture::ActionRequest& request)
{
    if (!desktopSelection(request)) return {};
    const Capture::ScreenBinding* chosen{};
    qint64 largest{};
    for (const auto& binding : request.screens) {
        if (!current(binding)) continue;
        const auto intersection = request.sourceRect.intersected(binding.sourcePixels);
        if (intersection.isEmpty()) continue;
        const qint64 area = qint64(intersection.width()) * intersection.height();
        if (binding.sourcePixels.contains(request.sourceRect.topLeft())) { chosen = &binding; break; }
        if (area > largest) { largest = area; chosen = &binding; }
    }
    if (!chosen) return {};
    const auto selection = logicalSelection(*chosen, request.sourceRect);
    if (!selection) return {};
    return CaptureAnchor{*chosen, *selection};
}

bool placeCapturePanel(QWidget& widget, const CaptureAnchor& anchor)
{
    auto* screen = anchor.currentScreen();
    if (!screen || widget.isVisible()) return false;
    widget.setScreen(screen);
    widget.ensurePolished();
    if (auto* layout = widget.layout()) layout->activate();
    if (!widget.windowFlags().testFlag(::Qt::FramelessWindowHint)) (void)widget.winId();
    const auto size = widget.frameSize();
    const auto desired = anchor.logicalSelection.topLeft().toPoint();
    QVector<QRect> areas;
    appendOutsideAreas(areas, anchor.binding.logicalWorkArea, anchor.logicalSelection);
    std::optional<QPoint> nearest;
    double distance{};
    for (const auto& area : areas) {
        if (size.width() > area.width() || size.height() > area.height()) continue;
        const auto candidate = clampedPosition(area, size, desired);
        const auto dx = double(candidate.x()) - desired.x(), dy = double(candidate.y()) - desired.y();
        const auto squared = dx * dx + dy * dy;
        if (!nearest || squared < distance) { nearest = candidate; distance = squared; }
    }
    widget.move(nearest.value_or(clampedPosition(screen->availableGeometry(), size, desired)));
    return true;
}

QVector<QRect> outsideCaptureAreas(const Capture::ActionRequest& request)
{
    QVector<QRect> result;
    if (!desktopSelection(request)) return result;
    for (const auto& binding : request.screens) {
        if (!current(binding)) continue;
        if (const auto selection = logicalSelection(binding, request.sourceRect))
            appendOutsideAreas(result, binding.logicalWorkArea, *selection);
    }
    return result;
}

} // namespace HuhuCapture::UI::Qt
