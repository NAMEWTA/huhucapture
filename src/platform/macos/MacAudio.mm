#include "platform/macos/MacAudio.h"

#include <CoreMedia/CoreMedia.h>
extern "C" {
#include <libswresample/swresample.h>
}

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace HuhuCapture::Platform::MacOS {
namespace {
using Recording::AudioReadResult;
using Recording::AudioSource;
using Clock = Core::MediaClock;
constexpr int rate = AudioSource::sampleRate;
constexpr int channels = AudioSource::channels;
using Samples = std::chrono::duration<std::int64_t, std::ratio<1, rate>>;
constexpr int maxChannels = 8;
constexpr int maxInputFrames = 16384;

// Convert both devices from host time to a common integer PCM grid. Query once
// before SCStream starts. Callback delivery latency must never shift samples.
struct Anchor {
    Clock::time_point steady;
    CMTime host{kCMTimeInvalid};
    Anchor()
    {
        auto best = Clock::duration::max();
        for (int i = 0; i < 5; ++i) {
            const auto start = Clock::now();
            const auto timestamp = CMClockGetTime(CMClockGetHostTimeClock());
            const auto elapsed = Clock::now() - start;
            if (elapsed < best && CMTIME_IS_NUMERIC(timestamp)) {
                best = elapsed;
                steady = start + elapsed / 2;
                host = timestamp;
            }
        }
    }
    std::optional<std::int64_t> index(CMTime timestamp) const noexcept
    {
        if (!CMTIME_IS_NUMERIC(timestamp) || !CMTIME_IS_NUMERIC(host)) return {};
        const auto delta = CMTimeConvertScale(CMTimeSubtract(timestamp, host), rate,
            kCMTimeRoundingMethod_RoundHalfAwayFromZero);
        if (!CMTIME_IS_NUMERIC(delta) || delta.value < -rate * 60 || delta.value > rate * 60 * 130)
            return {};
        return delta.value;
    }
};

struct Block {
    CMBlockBufferRef value{};
    ~Block() { if (value) CFRelease(value); }
};

AVSampleFormat sampleFormat(const AudioStreamBasicDescription& format)
{
    const auto flags = format.mFormatFlags;
    if (format.mFormatID != kAudioFormatLinearPCM || !format.mChannelsPerFrame ||
        format.mChannelsPerFrame > maxChannels || !(format.mSampleRate >= 8000 && format.mSampleRate <= 192000) ||
        std::trunc(format.mSampleRate) != format.mSampleRate || (flags & kAudioFormatFlagIsBigEndian))
        return AV_SAMPLE_FMT_NONE;
    AVSampleFormat result = AV_SAMPLE_FMT_NONE;
    if (flags & kAudioFormatFlagIsFloat) {
        if (format.mBitsPerChannel == 32) result = AV_SAMPLE_FMT_FLT;
        if (format.mBitsPerChannel == 64) result = AV_SAMPLE_FMT_DBL;
    } else if (flags & kAudioFormatFlagIsSignedInteger) {
        if (format.mBitsPerChannel == 16) result = AV_SAMPLE_FMT_S16;
        if (format.mBitsPerChannel == 32) result = AV_SAMPLE_FMT_S32;
    }
    const bool planar = flags & kAudioFormatFlagIsNonInterleaved;
    if (format.mBytesPerFrame != (planar ? 1 : format.mChannelsPerFrame) * (format.mBitsPerChannel / 8))
        return AV_SAMPLE_FMT_NONE;
    return planar ? av_get_planar_sample_fmt(result) : result;
}

// One producer per SCStream output type. Conversion runs outside the consumer
// mutex. The scratch buffer grows only when the native block size grows.
struct Converter {
    SwrContext* context{};
    int inputRate{}, inputChannels{};
    AVSampleFormat inputFormat{AV_SAMPLE_FMT_NONE};
    std::vector<float> scratch;
    std::int64_t predicted{}, produced{};
    ~Converter() { swr_free(&context); }

    bool configure(const AudioStreamBasicDescription& description, std::int64_t first)
    {
        const auto format = sampleFormat(description);
        if (format == AV_SAMPLE_FMT_NONE) return false;
        if (context) return inputRate == description.mSampleRate &&
            inputChannels == static_cast<int>(description.mChannelsPerFrame) && inputFormat == format;
        inputRate = static_cast<int>(description.mSampleRate);
        inputChannels = static_cast<int>(description.mChannelsPerFrame);
        inputFormat = format;
        produced = predicted = first;
        AVChannelLayout input{}, stereo = AV_CHANNEL_LAYOUT_STEREO;
        av_channel_layout_default(&input, inputChannels);
        const auto status = swr_alloc_set_opts2(&context, &stereo, AV_SAMPLE_FMT_FLT, rate,
            &input, inputFormat, inputRate, 0, nullptr);
        av_channel_layout_uninit(&input);
        if (status < 0) return false;
        if (inputChannels == 1) {
            const double matrix[]{1, 1};
            if (swr_set_matrix(context, matrix, 1) < 0) return false;
        }
        return swr_init(context) >= 0;
    }

    int convert(CMSampleBufferRef buffer, std::int64_t pts)
    {
        const auto frames = CMSampleBufferGetNumSamples(buffer);
        const auto description = CMSampleBufferGetFormatDescription(buffer);
        const auto* asbd = description ? CMAudioFormatDescriptionGetStreamBasicDescription(description) : nullptr;
        if (!asbd || frames <= 0 || frames > maxInputFrames || !configure(*asbd, pts)) return -EINVAL;
        // Refuse discontinuities. Small physical-clock drift is compensated
        // gradually in the resampler, without padding a missing audio block.
        if (std::abs(pts - predicted) > rate / 1000) return -EPIPE;
        predicted = pts + av_rescale(frames, rate, inputRate);
        const auto phase = pts - produced - swr_get_delay(context, rate);
        if (std::abs(phase) > rate / 100) return -EPIPE;
        if (std::abs(phase) > rate / 2000 && swr_set_compensation(context, static_cast<int>(phase), rate) < 0)
            return -EIO;

        alignas(AudioBufferList) std::byte storage[offsetof(AudioBufferList, mBuffers) + maxChannels * sizeof(AudioBuffer)]{};
        auto* list = reinterpret_cast<AudioBufferList*>(storage);
        // CoreMedia can reject even an oversized list as ArrayTooSmall.
        // Advertise exactly one buffer per PCM plane.
        const bool planar = av_sample_fmt_is_planar(inputFormat);
        const auto planes = planar ? asbd->mChannelsPerFrame : 1u;
        const auto size = offsetof(AudioBufferList, mBuffers) + planes * sizeof(AudioBuffer);
        Block block;
        if (CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(buffer, nullptr, list, size,
                nullptr, nullptr, kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment, &block.value))
            return -EIO;
        if (list->mNumberBuffers != planes) return -EINVAL;
        const std::uint8_t* input[maxChannels]{};
        for (unsigned i = 0; i < list->mNumberBuffers; ++i) {
            const auto& plane = list->mBuffers[i];
            if (!plane.mData || plane.mNumberChannels != (planar ? 1u : asbd->mChannelsPerFrame) ||
                plane.mDataByteSize < static_cast<std::size_t>(frames) * asbd->mBytesPerFrame) return -EINVAL;
            input[i] = static_cast<const std::uint8_t*>(plane.mData);
        }
        const auto capacity = swr_get_out_samples(context, static_cast<int>(frames));
        if (capacity <= 0 || capacity > maxInputFrames * 7) return -ENOBUFS;
        scratch.resize(static_cast<std::size_t>(capacity) * channels);
        std::uint8_t* output[]{reinterpret_cast<std::uint8_t*>(scratch.data())};
        const auto count = swr_convert(context, output, capacity, input, static_cast<int>(frames));
        if (count < 0) return -EIO;
        for (int i = 0; i < count * channels; ++i) if (!std::isfinite(scratch[i])) return -EINVAL;
        return count;
    }
};

struct Ring {
    Converter converter;
    std::vector<float> pcm;
    std::int64_t begin{}, end{};
    bool active{};
    bool append(std::int64_t index, std::span<const float> samples, bool reading)
    {
        if (!active) { begin = end = index; active = true; }
        const auto capacity = static_cast<std::int64_t>(pcm.size() / channels);
        const auto frames = static_cast<std::int64_t>(samples.size() / channels);
        if (index != end || frames > capacity) return false;
        if (end + frames - begin > capacity) {
            if (reading) return false;
            begin = end + frames - capacity;
        }
        const auto start = static_cast<std::size_t>((end % capacity + capacity) % capacity) * channels;
        const auto first = std::min(samples.size(), pcm.size() - start);
        std::copy_n(samples.data(), first, pcm.data() + start);
        std::copy_n(samples.data() + first, samples.size() - first, pcm.data());
        end += frames;
        return true;
    }
    void mix(std::int64_t index, std::span<float> output)
    {
        const auto size = static_cast<std::int64_t>(pcm.size());
        auto cursor = static_cast<std::size_t>((index * channels % size + size) % size);
        for (auto& sample : output) {
            sample += pcm[cursor++];
            if (cursor == pcm.size()) cursor = 0;
        }
        begin = index + static_cast<std::int64_t>(output.size() / channels);
    }
};

struct State {
    Anchor anchor;
    std::array<Ring, 2> tracks;
    std::mutex mutex;
    std::condition_variable_any changed;
    int error{};
    bool reading{};
    void push(bool microphone, CMSampleBufferRef sample) noexcept
    {
        auto& track = tracks[microphone ? 1 : 0];
        if (track.pcm.empty()) return;
        {
            std::lock_guard lock(mutex);
            if (error) return; // never restart a failed converter
        }
        auto& converter = track.converter;
        const auto pts = sample && CMSampleBufferIsValid(sample) && CMSampleBufferDataIsReady(sample) ?
            anchor.index(CMSampleBufferGetPresentationTimeStamp(sample)) : std::nullopt;
        int frames{};
        try { frames = pts ? converter.convert(sample, *pts) : -EINVAL; }
        catch (...) { frames = -ENOMEM; }
        {
            std::lock_guard lock(mutex);
            if (error) return;
            if (frames < 0) error = -frames;
            else if (frames > 0) {
                if (!track.append(converter.produced,
                    {converter.scratch.data(), static_cast<std::size_t>(frames) * channels}, reading)) error = ENOBUFS;
                converter.produced += frames;
            }
        }
        changed.notify_all();
    }
};

class Source final : public AudioSource {
    std::shared_ptr<State> state_;
    std::optional<Clock::time_point> origin_;
    std::int64_t first_{}, delivered_{};
public:
    explicit Source(std::shared_ptr<State> state) : state_(std::move(state)) {}
    AudioReadResult prepare(Clock::time_point deadline, std::stop_token stop) override
    {
        auto& state = *state_;
        std::unique_lock lock(state.mutex);
        const auto ready = state.changed.wait_until(lock, stop, deadline, [&] {
            if (state.error) return true;
            for (const auto& track : state.tracks) if (!track.pcm.empty() && !track.active) return false;
            return true;
        });
        if (stop.stop_requested()) return {0, {}, true};
        if (state.error) return {state.error, "The selected macOS audio format, timestamp or queue is invalid"};
        if (!ready) return {ETIMEDOUT, "A requested microphone or system audio stream did not start"};
        return {};
    }
    AudioReadResult read(Clock::time_point begin, std::span<float> output,
        Clock::time_point deadline, std::stop_token stop) override
    {
        if (output.empty() || output.size() % channels || output.size() / channels > maxInputFrames)
            return {EINVAL, "Invalid macOS audio block size"};
        auto& state = *state_;
        if (!origin_) {
            origin_ = begin;
            first_ = std::chrono::round<Samples>(begin - state.anchor.steady).count();
        }
        if (begin != *origin_ + std::chrono::duration_cast<Clock::duration>(Samples{delivered_}))
            return {EINVAL, "A noncontiguous audio interval was requested"};
        const auto index = first_ + delivered_;
        const auto frames = static_cast<std::int64_t>(output.size() / channels);
        std::unique_lock lock(state.mutex);
        state.reading = true;
        const auto ready = state.changed.wait_until(lock, stop, deadline, [&] {
            if (state.error) return true;
            for (const auto& track : state.tracks)
                if (!track.pcm.empty() && (!track.active || track.end < index + frames)) return false;
            return true;
        });
        if (stop.stop_requested()) return {0, {}, true};
        if (state.error) return {state.error, "A macOS audio stream changed format, lost samples or exceeded its queue"};
        if (!ready) return {ETIMEDOUT, "A requested macOS audio stream stopped delivering samples"};
        for (const auto& track : state.tracks)
            if (!track.pcm.empty() && track.begin > index) return {EPIPE, "A macOS audio stream lost the requested interval"};
        std::fill(output.begin(), output.end(), 0.0f);
        for (auto& track : state.tracks) if (!track.pcm.empty()) track.mix(index, output);
        for (auto& sample : output) sample = std::clamp(sample, -1.0f, 1.0f);
        delivered_ += frames;
        return {};
    }
};
} // namespace

MacAudio makeAudio(bool systemAudio, bool microphone, std::uint64_t maximumQueuedBytes)
{
    const auto count = static_cast<unsigned>(systemAudio) + static_cast<unsigned>(microphone);
    if (!count) return {};
    auto state = std::make_shared<State>();
    const auto frames = maximumQueuedBytes / count / channels / sizeof(float);
    if (frames < 2048 || maximumQueuedBytes > 64ull * 1024 * 1024) state->error = ENOBUFS;
    else {
        if (systemAudio) state->tracks[0].pcm.resize(frames * channels);
        if (microphone) state->tracks[1].pcm.resize(frames * channels);
    }
    return {std::make_unique<Source>(state), [state](bool mic, CMSampleBufferRef sample) {
        state->push(mic, sample);
    }};
}

} // namespace HuhuCapture::Platform::MacOS
