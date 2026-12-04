#pragma once

#include "capture/CaptureTypes.h"

class QWidget;

namespace HuhuCapture::UI::Qt {

// Geometry from one native selection. May be retained by a GUI completion
// callback. The bound screen must still match when opening the window.
struct CaptureAnchor {
    Capture::ScreenBinding binding;
    QRectF logicalSelection;
    QScreen* currentScreen() const;
};

std::optional<CaptureAnchor> captureAnchor(const Capture::ActionRequest& request);
bool placeCapturePanel(QWidget& widget, const CaptureAnchor& anchor);
QVector<QRect> outsideCaptureAreas(const Capture::ActionRequest& request);

} // namespace HuhuCapture::UI::Qt
