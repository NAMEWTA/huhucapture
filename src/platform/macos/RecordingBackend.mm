#include "platform/macos/MacAudio.h"
#include "recording/GifRecording.h"
#include "recording/PlatformRecording.h"
#include "recording/SoftwareMp4Recording.h"

#import <AVFoundation/AVFoundation.h>
#include <cerrno>
#include <utility>

namespace HuhuCapture::Recording {

namespace {
using Clock = Core::MediaClock;
AudioReadResult authorizeMicrophone(std::stop_token stop)
{
    if (stop.stop_requested()) return {0, {}, true};
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] == AVAuthorizationStatusNotDetermined) {
        // This runs on the recording worker. The OS can finish its prompt
        // after cancellation; the completion block owns only the semaphore.
        auto signal = dispatch_semaphore_create(0);
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL) {
            dispatch_semaphore_signal(signal);
        }];
        const auto deadline = Clock::now() + std::chrono::minutes(1);
        while (dispatch_semaphore_wait(signal, dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC))) {
            if (stop.stop_requested()) return {0, {}, true};
            if (Clock::now() >= deadline) return {ETIMEDOUT, "Microphone authorization timed out"};
        }
    }
    if (stop.stop_requested()) return {0, {}, true};
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] != AVAuthorizationStatusAuthorized)
        return {EACCES, "Allow microphone access in System Settings > Privacy & Security > Microphone, then retry"};
    return {};
}

} // namespace

Backend desktopRecordingBackend(DesktopRecordingControls)
{
    return [](const BackendRequest& request, Platform::FileHandle writer,
        const BackendEvents& events, std::stop_token stop) -> BackendResult {
        @autoreleasepool {
            BackendResult result;
            if (stop.stop_requested()) { result.stopRequested = true; return result; }
            auto selected = request;
            if (request.format == Format::Mp4) {
                const auto region = alignedMp4Region(request.region, request.maximumFrameBytes);
                if (!region) {
                    result.media.fail(Core::RecordingStage::Prepare, EINVAL);
                    result.detail = "The selected area cannot be aligned for MP4 recording";
                    return result;
                }
                selected.region = *region;
            } else if (request.systemAudio || request.microphone) {
                result.media.fail(Core::RecordingStage::Prepare, EINVAL);
                result.detail = "GIF recording does not support audio";
                return result;
            }
            if (request.microphone) {
                const auto access = authorizeMicrophone(stop);
                if (access.cancelled) { result.stopRequested = true; return result; }
                if (!access) {
                    result.media.fail(Core::RecordingStage::Prepare, access.error);
                    result.detail = access.detail;
                    return result;
                }
            }
            auto audio = Platform::MacOS::makeAudio(request.systemAudio, request.microphone,
                request.maximumQueuedAudioBytes);
            auto video = Platform::MacOS::makeFrameSource(selected, std::move(audio.callback), stop);
            if (selected.format == Format::Gif)
                return runGifRecording(selected, std::move(writer), std::move(video), events, stop);
            return runSoftwareMp4Recording(selected, std::move(writer), std::move(video),
                std::move(audio.source), events, stop);
        }
    };
}

} // namespace HuhuCapture::Recording
