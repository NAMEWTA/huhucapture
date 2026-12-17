#include "platform/DesktopSnapshot.h"
#include "platform/NativeScrollSource.h"
#include "platform/macos/MacCapture.h"
#include "platform/macos/MacScreenLayout.h"
#include <iostream>
#include <stdexcept>

using namespace HuhuCapture;
using namespace std::chrono_literals;

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
} // namespace

int main()
try {
    // Every branch stops before SCShareableContent. Safe for headless CI,
    // including machines without a Screen Recording privacy grant.
    std::stop_source cancelled;
    cancelled.request_stop();
    const auto stop = cancelled.get_token();
    const auto snapshot = Platform::captureNativeDesktop(stop);
    require(snapshot.failure.code == Capture::Failure::Code::Cancelled && snapshot.image.isNull(),
        "cancelled snapshot cannot publish pixels");
    Platform::ScreenCaptureBackend backend(stop);
    const auto still = backend.capture({});
    require(still.failure.code == Capture::Failure::Code::Cancelled && still.image.isNull(),
        "backend lifetime cancellation is observed even without a request token");
    Platform::NativeScrollSource scrolling(0, 0, 20, 20, stop);
    require(!scrolling.capture() && scrolling.pixels().empty(), "cancelled scroll never starts streaming");

    Recording::BackendRequest request;
    request.region = {0, 0, 20, 20};
    std::atomic_int callbacks{};
    auto video = Platform::MacOS::makeFrameSource(request, [&](bool, CMSampleBufferRef) { ++callbacks; }, stop);
    require(video && video->kind() == Core::FrameSourceKind::ScreenCaptureKit, "native source identity");
    require(video->read(Core::MediaClock::now() + 5s, {}).status == Core::FrameReadStatus::Stopped,
        "cancelled startup reports stopped");
    video->stopAndWait(); video->stopAndWait();
    require(!callbacks, "no audio on cancelled startup");

    const auto rejected = [](const Recording::BackendRequest& invalid) {
        auto source = Platform::MacOS::makeFrameSource(invalid, {}, {});
        auto frame = source->read(Core::MediaClock::now(), {});
        require(frame.status == Core::FrameReadStatus::Failed && !frame.frame && !frame.detail.empty(),
            "invalid source must fail closed before requesting capture access");
        source->stopAndWait();
    };
    request.systemAudio = false;
    request.region.width = 0;
    rejected(request);
    request.region.width = 20;
    request.framesPerSecond = 0;
    rejected(request);
    request.framesPerSecond = 30;
    request.maximumFrameBytes = 1;
    rejected(request);
    request.maximumFrameBytes = 4096;
    request.controls = std::make_shared<Core::CaptureControls>();
    rejected(request);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
