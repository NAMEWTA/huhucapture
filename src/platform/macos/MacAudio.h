#pragma once

#include "platform/macos/MacCapture.h"
#include "recording/AudioSource.h"

namespace HuhuCapture::Platform::MacOS {

// Both endpoints share only bounded PCM state. The callback never borrows a
// recording worker object or keeps the SCStream/sample buffer alive.
struct MacAudio {
    std::unique_ptr<Recording::AudioSource> source;
    AudioCallback callback;
};
MacAudio makeAudio(bool systemAudio, bool microphone, std::uint64_t maximumQueuedBytes);

} // namespace HuhuCapture::Platform::MacOS
