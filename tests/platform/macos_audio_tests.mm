#include "macos_audio_fixture.h"

#include <array>
#include <cerrno>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>

namespace mac = HuhuCapture::Platform::MacOS;
using Clock = HuhuCapture::Core::MediaClock;
using namespace std::chrono_literals;

namespace {
void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

using HuhuCapture::Tests::feed;

void mix()
{
    auto audio = mac::makeAudio(true, true, 1 << 20);
    const auto base = CMTimeSubtract(CMClockGetTime(CMClockGetHostTimeClock()), CMTimeMake(1, 100));
    const auto origin = Clock::now();
    feed(audio, false, base, 4096);
    require(audio.source->prepare(Clock::now(), {}).error == ETIMEDOUT, "Do not omit a requested microphone");
    feed(audio, true, base, 4096);
    require(bool(audio.source->prepare(Clock::now(), {})), "Both requested sources ready");
    std::array<float, 2048> out;
    for (int block = 0; block < 3; ++block) {
        const auto tick = origin + std::chrono::nanoseconds(1024ll * block * 1000000000 / 48000);
        require(bool(audio.source->read(tick, out, Clock::now(), {})), "Contiguous 1024 frame PCM intervals");
        for (unsigned i = 0; i < out.size(); i += 2)
            require(out[i] == 1 && std::abs(out[i + 1] - 0.25f) < 0.001f, "Resample mono, mix both channels, limit");
    }
    require(audio.source->read(origin, out, Clock::now(), {}).error == EINVAL, "Reject timeline rewind");
    audio.source.reset();
    audio.callback(true, nullptr); // A late callback owns no worker pointer.
}

void drift()
{
    // Advance two minutes of device timestamps without recording any live
    // audio. A 400 ppm mismatch is 2304 frames here, well beyond a block.
    auto audio = mac::makeAudio(true, true, 2 * 8192 * 2 * sizeof(float));
    const auto host = CMClockGetTime(CMClockGetHostTimeClock());
    const auto origin = Clock::now() + 1ms;
    std::array<float, 960> out;
    std::int64_t micTime{};
    for (int packet = 0; packet < 12000; ++packet) {
        feed(audio, false, CMTimeAdd(host, CMTimeMake(packet, 100)), 480);
        while (micTime <= packet * 10000ll) {
            feed(audio, true, CMTimeAdd(host, CMTimeMake(micTime, 1000000)), 441);
            micTime += 10004;
        }
        if (packet < 3) continue;
        const auto begin = origin + 10ms * (packet - 3);
        require(bool(audio.source->read(begin, out, Clock::now(), {})), "Retain both clocks through PCM ring wrap");
        require(std::abs(out.back() - 0.25f) < .001f, "Clock correction preserves both streams");
    }
    std::stop_source cancel;
    std::jthread thread([&] { std::this_thread::sleep_for(10ms); cancel.request_stop(); });
    std::array<float, 8192> pending;
    const auto begin = origin + 10ms * (12000 - 3);
    require(audio.source->read(begin, pending, Clock::now() + 2s, cancel.get_token()).cancelled,
        "Stop a consumer waiting for audio without a GUI callback");
    for (int packet = 12000; packet < 12020; ++packet)
        feed(audio, false, CMTimeAdd(host, CMTimeMake(packet, 100)), 480);
    require(audio.source->read(begin, out, Clock::now(), {}).error == ENOBUFS, "Fail an overrun without losing queued samples");
}

void errors()
{
    auto disabled = mac::makeAudio(false, false, 0);
    require(!disabled.source && !disabled.callback, "No audio path requested");
    auto tiny = mac::makeAudio(true, true, 2048);
    require(tiny.source->prepare(Clock::now(), {}).error == ENOBUFS, "Enforce combined PCM queue budget");
    auto audio = mac::makeAudio(true, false, 1 << 20);
    std::stop_source stop;
    stop.request_stop();
    require(audio.source->prepare(Clock::now() + 1s, stop.get_token()).cancelled, "Preparation is cancellable");
    const auto base = CMClockGetTime(CMClockGetHostTimeClock());
    feed(audio, false, base);
    feed(audio, false, CMTimeAdd(base, CMTimeMake(4096, 48000)));
    require(audio.source->prepare(Clock::now(), {}).error == EPIPE, "A missing block cannot become silence");
    auto invalid = mac::makeAudio(true, false, 1 << 20);
    feed(invalid, false, base, 2048, std::numeric_limits<float>::quiet_NaN());
    require(invalid.source->prepare(Clock::now(), {}).error == EINVAL, "Nonfinite input rejected");
}
} // namespace

int main()
{
    try {
        mix();
        drift();
        errors();
        std::cout << "PASS CoreMedia planar system audio, mono microphone resampling, mix, timing and failures\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
