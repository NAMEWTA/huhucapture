#pragma once

#include "recording/RecordingBackend.h"
#include <CoreMedia/CMSampleBuffer.h>

class QScreen;

namespace HuhuCapture::Platform::MacOS {

// GUI thread only. Publish the stable Quartz identifiers, never Cocoa objects,
// to the worker's immutable control and screen snapshots.
std::uintptr_t windowId(std::uintptr_t nativeView) noexcept;
std::uintptr_t displayId(QScreen* screen) noexcept;
bool screenCaptureAuthorized() noexcept;
bool desktopSessionActive() noexcept;
bool requestAutomaticScrolling() noexcept;

// Borrowed sample, valid only for the call. Audio delivery is serialized and
// drained before stopAndWait returns. Frames are already cropped to the
// request, with a local (0, 0) origin and opaque tightly packed BGRA pixels.
using AudioCallback = std::function<void(bool microphone, CMSampleBufferRef)>;
std::unique_ptr<Core::FrameSource> makeFrameSource(const Recording::BackendRequest& request,
    AudioCallback callback, std::stop_token stop);

} // namespace HuhuCapture::Platform::MacOS
