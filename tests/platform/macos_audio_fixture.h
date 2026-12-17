#pragma once
#include "platform/macos/MacAudio.h"
#include <CoreMedia/CoreMedia.h>
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace HuhuCapture::Tests {

struct Sample {
    CMAudioFormatDescriptionRef format{};
    CMBlockBufferRef block{};
    CMSampleBufferRef value{};
    ~Sample()
    {
        if (value) CFRelease(value);
        if (block) CFRelease(block);
        if (format) CFRelease(format);
    }
};

// Real CoreMedia buffers with known inputs, independent of TCC and the
// default device. The callback must finish borrowing before this returns.
inline void feed(Platform::MacOS::MacAudio& audio, bool microphone, CMTime start, int count = 2048, float right = -0.25f)
{
    const auto require = [](bool ok, const char* detail) { if (!ok) throw std::runtime_error(detail); };
    AudioStreamBasicDescription asbd{};
    asbd.mFormatID = kAudioFormatLinearPCM;
    asbd.mFormatFlags = kAudioFormatFlagIsPacked | (microphone ? kAudioFormatFlagIsSignedInteger :
        kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved);
    asbd.mSampleRate = microphone ? 44100 : 48000;
    asbd.mFramesPerPacket = 1;
    asbd.mChannelsPerFrame = microphone ? 1 : 2;
    asbd.mBitsPerChannel = microphone ? 16 : 32;
    asbd.mBytesPerFrame = asbd.mBytesPerPacket = asbd.mBitsPerChannel / 8;
    const std::size_t bytes = count * asbd.mBytesPerFrame * asbd.mChannelsPerFrame;
    std::vector<std::int16_t> mono(count, 16384);
    std::vector<float> stereo(count * 2, 0.75f);
    std::fill(stereo.begin() + count, stereo.end(), right);
    Sample sample;
    require(!CMAudioFormatDescriptionCreate(nullptr, &asbd, 0, nullptr, 0, nullptr, nullptr,
        &sample.format), "Create native PCM description");
    auto* data = microphone ? static_cast<void*>(mono.data()) : static_cast<void*>(stereo.data());
    require(!CMBlockBufferCreateWithMemoryBlock(nullptr, data, bytes, kCFAllocatorNull, nullptr,
        0, bytes, 0, &sample.block), "Create native PCM block");
    require(!CMAudioSampleBufferCreateReadyWithPacketDescriptions(nullptr, sample.block, sample.format,
        count, start, nullptr, &sample.value), "Create native audio sample buffer");
    audio.callback(microphone, sample.value);
}

} // namespace HuhuCapture::Tests
