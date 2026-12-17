#include "platform/macos/MacRecordingVideo.h"
#include <VideoToolbox/VideoToolbox.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <libavutil/opt.h>
#include <libavutil/hwcontext_videotoolbox.h>
}
#include <algorithm>

namespace HuhuCapture::Platform::MacOS {

MacRecordingVideo::~MacRecordingVideo() { av_frame_free(&mapped_); }

bool MacRecordingVideo::open(AVCodecContext* codec, AVFrame* frame) noexcept
{
    codec->pix_fmt = AV_PIX_FMT_VIDEOTOOLBOX;
    codec->sw_pix_fmt = AV_PIX_FMT_NV12;
    codec->max_b_frames = 0;
    // VBR target scales with pixel rate and stays in VideoToolbox's SInt32 range.
    codec->bit_rate = std::clamp<std::int64_t>(
        std::int64_t{codec->width} * codec->height * codec->framerate.num / 5, 1'000'000, 100'000'000);
    if (av_opt_set_int(codec->priv_data, "allow_sw", 0, 0) < 0 ||
        av_opt_set_int(codec->priv_data, "realtime", 1, 0) < 0) return false;

    AVBufferRef* device{};
    if (av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_VIDEOTOOLBOX, nullptr, nullptr, 0) < 0) return false;
    codec->hw_frames_ctx = av_hwframe_ctx_alloc(device);
    av_buffer_unref(&device);
    if (!codec->hw_frames_ctx) return false;
    auto* pool = reinterpret_cast<AVHWFramesContext*>(codec->hw_frames_ctx->data);
    pool->width = codec->width;
    pool->height = codec->height;
    pool->format = codec->pix_fmt;
    pool->sw_format = codec->sw_pix_fmt;
    static_cast<AVVTFramesContext*>(pool->hwctx)->color_range = codec->color_range;
    mapped_ = av_frame_alloc();
    // Probe the actual frame layout and open the hardware-only session before
    // stream parameters or any file bytes are committed.
    return mapped_ && av_hwframe_ctx_init(codec->hw_frames_ctx) >= 0 &&
        avcodec_open2(codec, codec->codec, nullptr) >= 0 && !codec->has_b_frames && map(codec, frame);
}

AVFrame* MacRecordingVideo::map(AVCodecContext* codec, AVFrame* frame) noexcept
{
    if (mapped_->buf[0]) return mapped_; // first map from open()
    if (queued_ == pending_.size()) return nullptr;
    av_frame_unref(frame);
    if (av_hwframe_get_buffer(codec->hw_frames_ctx, frame, 0) < 0) return nullptr;
    frame->color_primaries = codec->color_primaries;
    frame->color_trc = codec->color_trc;
    frame->colorspace = codec->colorspace;
    frame->color_range = codec->color_range;
    frame->sample_aspect_ratio = codec->sample_aspect_ratio;
    if (av_vt_pixbuf_set_attachments(codec, reinterpret_cast<CVPixelBufferRef>(frame->data[3]), frame) < 0 ||
        av_hwframe_map(mapped_, frame, AV_HWFRAME_MAP_WRITE | AV_HWFRAME_MAP_OVERWRITE |
            AV_HWFRAME_MAP_DIRECT) < 0 || mapped_->format != AV_PIX_FMT_NV12 ||
        !mapped_->data[0] || !mapped_->data[1] || mapped_->linesize[0] < codec->width ||
        mapped_->linesize[1] < codec->width) {
        unmap();
        return nullptr;
    }
    return mapped_;
}

void MacRecordingVideo::unmap() noexcept
{
    if (mapped_) av_frame_unref(mapped_);
}

// The pinned h264_videotoolbox returns PTS but omits duration. With frame
// reordering disabled every packet must consume exactly one interval in order.
bool MacRecordingVideo::remember(const AVFrame& frame) noexcept
{
    if (queued_ == pending_.size()) return false;
    pending_[(head_ + queued_) % pending_.size()] = {frame.pts, frame.duration};
    ++queued_;
    return true;
}

bool MacRecordingVideo::restore(AVPacket& packet) noexcept
{
    if (!queued_ || packet.pts != pending_[head_].pts) return false;
    packet.duration = pending_[head_].duration;
    head_ = (head_ + 1) % pending_.size();
    --queued_;
    return true;
}

} // namespace HuhuCapture::Platform::MacOS
