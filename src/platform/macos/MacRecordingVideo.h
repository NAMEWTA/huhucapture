#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

struct AVCodecContext;
struct AVFrame;
struct AVPacket;

namespace HuhuCapture::Platform::MacOS {

// Worker-owned VideoToolbox adapter. FFmpeg owns the CoreVideo pool and keeps
// an AVBufferRef for each IOSurface until the encoder releases it.
class MacRecordingVideo final {
public:
    MacRecordingVideo() = default;
    ~MacRecordingVideo();
    MacRecordingVideo(const MacRecordingVideo&) = delete;
    MacRecordingVideo& operator=(const MacRecordingVideo&) = delete;

    bool open(AVCodecContext* codec, AVFrame* frame) noexcept;
    AVFrame* map(AVCodecContext* codec, AVFrame* frame) noexcept;
    void unmap() noexcept;
    bool remember(const AVFrame& frame) noexcept;
    bool restore(AVPacket& packet) noexcept;
    bool drained() const noexcept { return queued_ == 0; }

private:
    AVFrame* mapped_{};
    struct Interval { std::int64_t pts, duration; };
    std::array<Interval, 16> pending_{};
    std::size_t head_{}, queued_{};
};

} // namespace HuhuCapture::Platform::MacOS
