#pragma once

class QWindow;

namespace HuhuCapture::Platform::MacOS {

// Configure the already-created native tool panel before its first show.
void prepareCaptureOverlay(QWindow* window);
void activateCaptureWindow(QWindow* window);

} // namespace HuhuCapture::Platform::MacOS
