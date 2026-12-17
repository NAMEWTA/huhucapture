#include "platform/macos/MacCapture.h"
#include "platform/macos/MacScreenLayout.h"
#include "platform/macos/MacCapturePixels.h"
#include <QRegion>

#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <atomic>
#include <condition_variable>
#include <cerrno>
#include <mutex>
#include <unistd.h>

namespace HuhuCapture::Platform::MacOS {
namespace {
using namespace std::chrono_literals;
using Clock = Core::MediaClock;
using Failure = Capture::Failure;
using Code = Failure::Code;
using Controls = std::shared_ptr<const Core::CaptureControlSnapshot>;
using Status = Core::FrameReadStatus;

constexpr auto maxImageBytes = 512ull * 1024 * 1024;
constexpr auto maxWait = 5s;
std::atomic_uint64_t displayGeneration{1};
std::atomic_uint64_t sessionSequence{1};

// The callback owns no session pointers. It remains safe during teardown and
// invalidates even a change to another mode with the same nominal dimensions.
std::uint64_t generation()
{
    static const bool observing = CGDisplayRegisterReconfigurationCallback(
        [](CGDirectDisplayID, CGDisplayChangeSummaryFlags, void*) { ++displayGeneration; }, nullptr)
        == kCGErrorSuccess;
    return observing ? displayGeneration.load() : 0;
}

Failure inactiveDesktop()
{ return {Code::Unavailable, 0, QStringLiteral("An active macOS desktop session is required")}; }
Failure sourceChanged()
{ return {Code::SourceChanged, 0, QStringLiteral("The display layout or a capture control changed")}; }
Failure nativeError(NSError* error)
{
    if (error.code == SCStreamErrorUserDeclined)
        return {Code::Denied, error.code, QStringLiteral("Allow huhucapture in System Settings → Privacy & Security → Screen & System Audio Recording, then reopen the app.")};
    return {Code::Platform, error.code, error ? QString::fromNSString(error.localizedDescription) :
        QStringLiteral("ScreenCaptureKit did not provide valid display content")};
}

// Every framework completion exclusively captures heap-owned values. Late
// permission or sample callbacks cannot reach a cancelled worker's stack.
struct Completion {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    NSError* error{};
    void finish(NSError* result)
    {
        error = result;
        dispatch_semaphore_signal(done);
    }
    Failure await(std::stop_token stop, Clock::time_point deadline)
    {
        while (!stop.stop_requested()) {
            if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_MSEC)) == 0)
                return error ? nativeError(error) : Failure{};
            if (Clock::now() >= deadline)
                return {Code::Unavailable, 0, QStringLiteral("ScreenCaptureKit timed out")};
        }
        return {Code::Cancelled, 0, {}};
    }
};

struct PixelBuffer {
    CVPixelBufferRef data{};
    PixelBuffer() = default;
    PixelBuffer(const PixelBuffer& other) { reset(other.data); }
    PixelBuffer& operator=(const PixelBuffer& other) { reset(other.data); return *this; }
    ~PixelBuffer() { reset(nullptr); }
    void reset(CVPixelBufferRef next)
    {
        if (next) CVPixelBufferRetain(next);
        if (data) CVPixelBufferRelease(data);
        data = next;
    }
};

struct Tile {
    QRect destination;
    SCContentFilter* filter{};
    SCStreamConfiguration* config{};
};

struct Plan {
    Layout screens;
    QRect bounds;
    std::uint64_t version{};
    std::vector<Tile> tiles;
    Controls controls;
    QRegion gaps;
};

Failure prepare(Plan& plan, const Recording::BackendRequest* request, std::stop_token stop, Clock::time_point deadline)
{
    if (stop.stop_requested()) return {Code::Cancelled, 0, {}};
    if (!desktopSessionActive()) return inactiveDesktop();
    plan.version = generation();
    plan.screens = activeLayout();
    if (!plan.version || plan.screens.isEmpty()) return sourceChanged();
    for (const auto& screen : std::as_const(plan.screens)) plan.bounds |= screen.pixels;

    if (request) {
        const auto r = request->region;
        if (r.width <= 0 || r.height <= 0 || r.width > plan.bounds.width() || r.height > plan.bounds.height() ||
            !plan.bounds.contains(r.x, r.y) || !plan.bounds.contains(QRect(r.x, r.y, r.width, r.height)) ||
            !request->framesPerSecond || request->framesPerSecond > 240)
            return {Code::InvalidSnapshot, 0, QStringLiteral("Invalid ScreenCaptureKit selection or frame rate")};
        plan.bounds = {r.x, r.y, r.width, r.height};
        if (request->controls) {
            plan.controls = request->controls->snapshot.load(std::memory_order_acquire);
            if (!plan.controls) return sourceChanged();
        }
    }
    const auto layout = Core::pixelLayout(plan.bounds.width(), plan.bounds.height(), 4);
    if (!layout || layout->bytes > maxImageBytes || (request && layout->bytes > request->maximumFrameBytes))
        return {Code::Allocation, 0, QStringLiteral("The captured desktop exceeds the image memory budget")};

    struct Discovery : Completion { SCShareableContent* content{}; };
    auto discovery = std::make_shared<Discovery>();
    // Only an explicit user request reaches this permission-triggering API.
    [SCShareableContent getShareableContentExcludingDesktopWindows:YES onScreenWindowsOnly:YES
        completionHandler:^(SCShareableContent* content, NSError* error) {
            discovery->content = content;
            discovery->finish(error);
        }];
    if (auto error = discovery->await(stop, deadline)) return error;
    auto* content = discovery->content;
    if (!content) return nativeError(nil);
    NSMutableArray<SCWindow*>* excluded = [NSMutableArray array];
    if (plan.controls) {
        for (const auto& surface : plan.controls->surfaces) {
            if (!surface.nativeId) return sourceChanged();
            SCWindow* found = nil;
            for (SCWindow* window in content.windows)
                if (window.windowID == surface.nativeId && window.owningApplication.processID == getpid()) {
                    found = window;
                    break;
                }
            if (found) [excluded addObject:found];
            else if (surface.placement != Core::CaptureControlPlacement::Hidden)
                return {Code::Unavailable, 0, QStringLiteral("ScreenCaptureKit cannot verify the capture control window")};
        }
    }

    plan.gaps = QRegion(QRect({}, plan.bounds.size()));
    for (const auto& screen : std::as_const(plan.screens)) {
        const QRect region = screen.pixels & plan.bounds;
        if (region.isEmpty()) continue;
        SCDisplay* display = nil;
        for (SCDisplay* candidate in content.displays)
            if (candidate.displayID == screen.id) { display = candidate; break; }
        if (!display || QRectF::fromCGRect(display.frame).toRect() != screen.points) return sourceChanged();
        auto* filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:excluded];
        if (!filter || filter.pointPixelScale != screen.scale) return sourceChanged();

        auto* config = [SCStreamConfiguration new];
        config.width = region.width();
        config.height = region.height();
        config.sourceRect = CGRectMake(double(region.x() - screen.pixels.x()) / screen.scale,
            double(region.y() - screen.pixels.y()) / screen.scale, double(region.width()) / screen.scale,
            double(region.height()) / screen.scale);
        config.pixelFormat = kCVPixelFormatType_32BGRA;
        config.colorSpaceName = kCGColorSpaceSRGB;
        config.captureDynamicRange = SCCaptureDynamicRangeSDR;
        config.showsCursor = request && request->cursor;
        config.queueDepth = 4;
        if (request) {
            config.minimumFrameInterval = CMTimeMake(1, static_cast<int>(request->framesPerSecond));
            if (plan.tiles.empty()) {
                config.capturesAudio = request->systemAudio;
                config.captureMicrophone = request->microphone;
                if (config.capturesAudio) {
                    config.sampleRate = 48000;
                    config.channelCount = 2;
                }
            }
        }
        const auto destination = region.translated(-plan.bounds.topLeft());
        plan.gaps -= destination;
        plan.tiles.push_back({destination, filter, config});
    }
    if (plan.tiles.empty() || plan.version != generation()) return sourceChanged();
    return {};
}

// The IOSurface stays borrowed only for this read lock. Copy directly into
// the final owned image / frame pool, without a full-desktop staging buffer.
bool copyTile(const PixelBuffer& buffer, const QRect& destination, std::span<std::uint8_t> output,
    std::size_t stride)
{
    const auto pixel = buffer.data;
    const auto w = std::size_t(destination.width()), h = std::size_t(destination.height());
    if (!pixel || CVPixelBufferGetPixelFormatType(pixel) != kCVPixelFormatType_32BGRA ||
        CVPixelBufferGetWidth(pixel) != w || CVPixelBufferGetHeight(pixel) != h ||
        CVPixelBufferIsPlanar(pixel) ||
        CVPixelBufferLockBaseAddress(pixel, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) return false;
    struct Unlock {
        CVPixelBufferRef pixel;
        ~Unlock() { CVPixelBufferUnlockBaseAddress(pixel, kCVPixelBufferLock_ReadOnly); }
    } unlock{pixel};
    const auto* source = static_cast<const std::uint8_t*>(CVPixelBufferGetBaseAddress(pixel));
    const auto pitch = CVPixelBufferGetBytesPerRow(pixel);
    return source && copyOpaqueTile({source, CVPixelBufferGetDataSize(pixel)}, pitch, destination, output, stride);
}

QVector<QRect> windowRects(const Layout& layout)
{
    QVector<QRect> result;
    NSArray* visible = CFBridgingRelease(CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
    for (NSDictionary* window in visible) {
        if ([window[(__bridge NSString*)kCGWindowLayer] integerValue] != 0 ||
            [window[(__bridge NSString*)kCGWindowAlpha] doubleValue] <= 0) continue;
        CGRect bounds;
        if (!CGRectMakeWithDictionaryRepresentation(
                (__bridge CFDictionaryRef)window[(__bridge NSString*)kCGWindowBounds], &bounds)) continue;
        QRect pixels;
        for (const auto& s : layout) {
            const auto part = QRectF::fromCGRect(bounds).intersected(s.points);
            if (part.isEmpty()) continue;
            pixels |= QRectF(s.pixels.topLeft() + (part.topLeft() - s.points.topLeft()) * s.scale,
                part.size() * s.scale).toAlignedRect();
        }
        if (!pixels.isEmpty()) result.push_back(pixels);
    }
    return result;
}

Failure screenshot(NativeScreenshot& result, std::stop_token stop)
{
    Plan plan;
    const auto deadline = Clock::now() + maxWait;
    if (auto error = prepare(plan, nullptr, stop, deadline)) return error;
    struct Shot : Completion { PixelBuffer pixels; };
    std::vector<std::shared_ptr<Shot>> pending;
    for (const auto& tile : plan.tiles) {
        const auto shot = std::make_shared<Shot>();
        pending.push_back(shot);
        [SCScreenshotManager captureSampleBufferWithFilter:tile.filter configuration:tile.config
            completionHandler:^(CMSampleBufferRef sample, NSError* error) {
                if (!error && sample && CMSampleBufferIsValid(sample) && CMSampleBufferDataIsReady(sample))
                    shot->pixels.reset(CMSampleBufferGetImageBuffer(sample));
                shot->finish(error);
            }];
    }

    QImage image(plan.bounds.size(), QImage::Format_ARGB32);
    if (image.isNull()) return {Code::Allocation, 0, QStringLiteral("Unable to allocate the captured desktop")};
    if (!plan.gaps.isEmpty()) image.fill(qRgb(0, 0, 0));
    std::span<std::uint8_t> bytes(image.bits(), std::size_t(image.sizeInBytes()));
    for (std::size_t i = 0; i < plan.tiles.size(); ++i) {
        if (auto error = pending[i]->await(stop, deadline)) return error;
        if (!copyTile(pending[i]->pixels, plan.tiles[i].destination, bytes, image.bytesPerLine())) return nativeError(nil);
        pending[i].reset();
    }
    const auto cursor = cursorPixels(plan.screens);
    if (!cursor) return sourceChanged();
    result.desktop.cursor = *cursor;
    result.desktop.bounds = plan.bounds;
    result.desktop.windows = windowRects(plan.screens);
    for (const auto& s : std::as_const(plan.screens))
        result.desktop.displays.push_back({QString::number(s.id), s.id, s.pixels, s.rotation});
    if (plan.version != generation() || activeLayout() != plan.screens) return sourceChanged();
    if (!desktopSessionActive()) return inactiveDesktop();
    if (stop.stop_requested()) return {Code::Cancelled, 0, {}};
    result.image = std::move(image);
    return {};
}
} // namespace

NativeScreenshot takeScreenshot(std::stop_token stop)
{
    @autoreleasepool {
        NativeScreenshot result;
        result.failure = screenshot(result, stop);
        return result;
    }
}

struct StreamState {
    std::mutex mutex;
    std::condition_variable_any changed;
    // One retained latest surface per display. Intermediate frames can be
    // replaced without queueing a full desktop copy behind a slow encoder.
    std::vector<PixelBuffer> latest;
    Clock::time_point receivedAt;
    bool dirty{};
    std::atomic_bool closing{};
    AudioCallback audio;
    const char* failure{};
    std::int64_t error{};

    void fail(const char* detail, std::int64_t code = EIO)
    {
        std::lock_guard lock(mutex);
        if (!failure) { failure = detail; error = code; }
        changed.notify_all();
    }

    void accept(std::size_t index, CMSampleBufferRef sample, SCStreamOutputType type)
    {
        if (closing.load()) return;
        if (!sample || !CMSampleBufferIsValid(sample))
            return fail("Invalid ScreenCaptureKit sample");
        if (type == SCStreamOutputTypeAudio || type == SCStreamOutputTypeMicrophone) {
            if (!CMSampleBufferDataIsReady(sample)) return fail("Incomplete ScreenCaptureKit audio sample");
            if (audio) audio(type == SCStreamOutputTypeMicrophone, sample);
            return;
        }
        if (type != SCStreamOutputTypeScreen) return;
        NSArray* attachments = (__bridge NSArray*)CMSampleBufferGetSampleAttachmentsArray(sample, false);
        NSDictionary* info = attachments.firstObject;
        NSNumber* value = info[SCStreamFrameInfoStatus];
        if (!value) return fail("Missing ScreenCaptureKit frame status");
        const auto status = value.integerValue;
        if (status == SCFrameStatusIdle) return;
        if (status != SCFrameStatusComplete && status != SCFrameStatusStarted)
            return fail("The captured display was blanked, suspended or stopped", EPIPE);
        auto* pixel = CMSampleBufferGetImageBuffer(sample);
        if (!pixel || !CMSampleBufferDataIsReady(sample)) {
            if (status == SCFrameStatusStarted) return;
            return fail("ScreenCaptureKit produced an incomplete video sample");
        }
        std::lock_guard lock(mutex);
        latest[index].reset(pixel);
        receivedAt = Clock::now();
        dirty = true;
        changed.notify_one();
    }
};
} // namespace HuhuCapture::Platform::MacOS

@interface HuhuStreamOutput : NSObject <SCStreamDelegate, SCStreamOutput> {
@public
    std::shared_ptr<HuhuCapture::Platform::MacOS::StreamState> state;
    std::size_t slot;
}
@end

@implementation HuhuStreamOutput
- (void)stream:(SCStream*)stream didStopWithError:(NSError*)error
{
    state->fail("ScreenCaptureKit stopped the capture stream", error.code);
}
- (void)streamDidBecomeInactive:(SCStream*)stream
{
    state->fail("The shared display is no longer active", EPIPE);
}
- (void)stream:(SCStream*)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
    @autoreleasepool {
        try { state->accept(slot, sample, type); }
        catch (...) { state->fail("ScreenCaptureKit sample processing failed"); }
    }
}
@end

namespace HuhuCapture::Platform::MacOS {
namespace {
struct NativeStream {
    SCStream* stream{};
    HuhuStreamOutput* output{};
    bool system{}, microphone{};
};

class LiveCapture final : public Core::FrameSource {
    std::shared_ptr<StreamState> state_ = std::make_shared<StreamState>();
    dispatch_queue_t queue_ = dispatch_queue_create("huhucapture.screen", DISPATCH_QUEUE_SERIAL);
    std::vector<NativeStream> streams_;
    std::vector<PixelBuffer> acquired_;
    std::shared_ptr<Core::CaptureControls> controls_;
    Plan plan_;
    Core::FramePool pool_{{2, maxImageBytes * 2, 32768}};
    std::uint64_t sessionId_ = sessionSequence.fetch_add(1);
    std::uint64_t sequence_{};
    Failure startup_;

    bool valid() const
    {
        return plan_.version == generation() &&
            (!controls_ || controls_->snapshot.load(std::memory_order_acquire) == plan_.controls);
    }

    Failure start(const Recording::BackendRequest& request, std::stop_token stop)
    {
        const auto deadline = Clock::now() + request.firstFrameTimeout;
        if (stop.stop_requested()) return {Code::Cancelled, 0, {}};
        if ((request.systemAudio || request.microphone) && !state_->audio)
            return {Code::Unavailable, 0, QStringLiteral("The requested audio source is unavailable")};
        if (auto failure = prepare(plan_, &request, stop, deadline)) return failure;
        controls_ = request.controls;
        const auto format = Core::packedFrameFormat(Core::FramePixelFormat::Bgra8,
            plan_.bounds.width(), plan_.bounds.height(), {Core::ColorPrimaries::Bt709,
                Core::ColorTransfer::Srgb, Core::ColorMatrix::Rgb, Core::ColorRange::Full});
        if (!format || pool_.configure(*format) != Core::FramePoolStatus::Ready)
            return {Code::Allocation, 0, QStringLiteral("Unable to allocate the ScreenCaptureKit frame pool")};

        state_->latest.resize(plan_.tiles.size());
        acquired_.resize(plan_.tiles.size());
        streams_.reserve(plan_.tiles.size());
        for (const auto& tile : plan_.tiles) {
            if (stop.stop_requested()) return {Code::Cancelled, 0, {}};
            if (!valid()) return sourceChanged();
            auto* output = [HuhuStreamOutput new];
            output->state = state_;
            output->slot = streams_.size();
            auto* stream = [[SCStream alloc] initWithFilter:tile.filter configuration:tile.config delegate:output];
            NSError* error = nil;
            if (![stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:queue_ error:&error])
                return nativeError(error);
            streams_.push_back({stream, output});
            auto& current = streams_.back();
            if (tile.config.capturesAudio) {
                if (![stream addStreamOutput:output type:SCStreamOutputTypeAudio sampleHandlerQueue:queue_ error:&error])
                    return nativeError(error);
                current.system = true;
            }
            if (tile.config.captureMicrophone) {
                if (![stream addStreamOutput:output type:SCStreamOutputTypeMicrophone sampleHandlerQueue:queue_ error:&error])
                    return nativeError(error);
                current.microphone = true;
            }
            struct Start : Completion { std::atomic_bool abandoned{}; };
            const auto started = std::make_shared<Start>();
            [stream startCaptureWithCompletionHandler:^(NSError* result) {
                started->finish(result);
                if (!result && started->abandoned.load()) [stream stopCaptureWithCompletionHandler:nil];
            }];
            if (auto failure = started->await(stop, deadline)) {
                started->abandoned = true;
                return failure;
            }
        }
        return valid() ? Failure{} : sourceChanged();
    }

public:
    ~LiveCapture() override { stopAndWait(); }
    void initialize(const Recording::BackendRequest& request, AudioCallback callback, std::stop_token stop)
    {
        state_->audio = std::move(callback);
        startup_ = start(request, stop);
        if (startup_) stopAndWait();
    }
    Core::FrameSourceKind kind() const noexcept override { return Core::FrameSourceKind::ScreenCaptureKit; }

    Core::FrameRead read(Clock::time_point deadline, std::stop_token stop) override
    {
        if (stop.stop_requested() || startup_.code == Code::Cancelled) return {Status::Stopped, {}, 0, {}};
        if (startup_) return {Status::Failed, {}, startup_.nativeCode ? startup_.nativeCode : EIO, startup_.detail.toStdString()};
        if (!valid()) return {Status::Failed, {}, EPIPE, "The display layout or capture controls changed"};
        Core::FrameMetadata metadata;
        {
            std::unique_lock lock(state_->mutex);
            const auto ready = [this] {
                return state_->closing || state_->failure ||
                    (state_->dirty && std::all_of(state_->latest.begin(), state_->latest.end(),
                        [](const auto& pixel) { return pixel.data != nullptr; }));
            };
            state_->changed.wait_until(lock, stop, deadline, ready);
            if (stop.stop_requested() || state_->closing) return {Status::Stopped, {}, 0, {}};
            if (state_->failure) return {Status::Failed, {}, state_->error, state_->failure};
            if (!valid()) return {Status::Failed, {}, EPIPE, "The display layout or capture controls changed while waiting"};
            if (!ready()) {
                lock.unlock();
                if (!desktopSessionActive()) return {Status::Failed, {}, EPIPE, "The macOS desktop session is inactive"};
                return {Status::Idle, {}, 0, {}};
            }
            acquired_ = state_->latest;
            state_->dirty = false;
            metadata.timing.receivedAt = state_->receivedAt;
        }
        auto writable = pool_.tryAcquire();
        if (!writable) return {Status::Failed, {}, ENOBUFS, "ScreenCaptureKit frame pool exhausted"};
        auto pixels = writable->plane(0);
        for (const auto& gap : std::as_const(plan_.gaps)) {
            for (int row = gap.top(); row <= gap.bottom(); ++row) {
                const auto start = (std::size_t(row) * plan_.bounds.width() + gap.left()) * 4;
                auto strip = pixels.subspan(start, std::size_t(gap.width()) * 4);
                std::fill(strip.begin(), strip.end(), 0);
                Core::makeOpaque(strip);
            }
        }
        for (std::size_t i = 0; i < plan_.tiles.size(); ++i) {
            const bool ok = copyTile(acquired_[i], plan_.tiles[i].destination, pixels,
                std::size_t(plan_.bounds.width()) * 4);
            acquired_[i].reset(nullptr);
            if (!ok) return {Status::Failed, {}, EINVAL, "The ScreenCaptureKit frame size or pixel layout changed"};
        }
        if (stop.stop_requested()) return {Status::Stopped, {}, 0, {}};
        if (!valid()) return {Status::Failed, {}, EPIPE, "The display layout or capture controls changed during readback"};
        if (!desktopSessionActive()) return {Status::Failed, {}, EPIPE, "The macOS desktop session is inactive"};
        {
            std::lock_guard lock(state_->mutex);
            if (state_->failure) return {Status::Failed, {}, state_->error, state_->failure};
        }
        metadata.sourceId = metadata.sessionId = sessionId_;
        metadata.timing.sourceSequence = ++sequence_;
        return {Status::Frame, std::move(*writable).publish(metadata), 0, {}};
    }

    void stopAndWait() noexcept override
    {
        if (state_->closing.exchange(true)) return;
        state_->changed.notify_all();
        @autoreleasepool {
            dispatch_group_t group = dispatch_group_create();
            for (const auto& entry : streams_) {
                dispatch_group_enter(group);
                [entry.stream stopCaptureWithCompletionHandler:^(NSError*) { dispatch_group_leave(group); }];
            }
            // A failed framework connection cannot hold shutdown forever.
            // Detach every output then drain the serial callback queue even
            // if the framework misses its completion deadline.
            dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC));
            for (const auto& entry : streams_) {
                [entry.stream removeStreamOutput:entry.output type:SCStreamOutputTypeScreen error:nil];
                if (entry.system) [entry.stream removeStreamOutput:entry.output type:SCStreamOutputTypeAudio error:nil];
                if (entry.microphone) [entry.stream removeStreamOutput:entry.output type:SCStreamOutputTypeMicrophone error:nil];
            }
            dispatch_sync(queue_, ^{});
            state_->audio = {};
            streams_.clear();
            state_->latest.clear();
            acquired_.clear();
        }
    }
};
} // namespace

std::unique_ptr<Core::FrameSource> makeFrameSource(const Recording::BackendRequest& request,
    AudioCallback callback, std::stop_token stop)
{
    @autoreleasepool {
        auto source = std::make_unique<LiveCapture>();
        source->initialize(request, std::move(callback), stop);
        return source;
    }
}

} // namespace HuhuCapture::Platform::MacOS
