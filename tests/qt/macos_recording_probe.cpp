// --synthetic runs headlessly. The explicit desktop probe never requests access, captures microphone
// or system audio, or encodes a frame that contains anything but the test tile.
#include "../platform/macos_audio_fixture.h"
#include "platform/macos/MacScreenLayout.h"
#include "recording/GifRecording.h"
#include "recording/SoftwareMp4Recording.h"
#include "services/media/GifInspection.h"
#include "services/media/VideoInspection.h"

extern "C" {
#include <libavformat/avformat.h>
}

#include <QApplication>
#include <QFile>
#include <QPainter>
#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>
#include <cmath>
#include <future>
#include <iostream>
#include <thread>
#include <string_view>

namespace rec = HuhuCapture::Recording;
namespace core = HuhuCapture::Core;
namespace media = HuhuCapture::Media;
namespace mac = HuhuCapture::Platform::MacOS;
using namespace std::chrono_literals;
namespace {
void require(bool condition, const char* detail)
{ if (!condition) throw std::runtime_error(detail); }

class ColorTile final : public QWidget {
public:
    int tick{};
    ColorTile() : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {}
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const int shade = 80 + tick % 80;
        painter.fillRect(rect(), QColor(shade, shade, shade));
    }
};

struct Counts { unsigned frames{}, changes{}; bool stopped{}; };
class Verified final : public core::FrameSource {
    std::unique_ptr<core::FrameSource> source_;
    Counts& counts_;
    int previous_{-1};
public:
    Verified(std::unique_ptr<core::FrameSource> source, Counts& counts)
        : source_(std::move(source)), counts_(counts) {}
    core::FrameSourceKind kind() const noexcept override { return source_->kind(); }
    core::FrameRead read(core::MediaClock::time_point deadline, std::stop_token stop) override
    {
        auto result = source_->read(deadline, stop);
        if (result.status != core::FrameReadStatus::Frame) return result;
        const auto bytes = result.frame.plane(0);
        if (bytes.empty() || bytes.size() % 4) return {core::FrameReadStatus::Failed, {}, EIO, "Missing BGRA data"};
        for (std::size_t i = 0; i < bytes.size(); i += 4) {
            if (bytes[i] < 76 || bytes[i] > 163 || std::abs(bytes[i] - bytes[0]) > 2 ||
                std::abs(bytes[i + 1] - bytes[i]) > 2 || std::abs(bytes[i + 2] - bytes[i]) > 2 || bytes[i + 3] != 255)
                return {core::FrameReadStatus::Failed, {}, EIO, "The pattern was obscured or controls leaked into the region"};
        }
        ++counts_.frames;
        if (previous_ != bytes[1]) ++counts_.changes;
        previous_ = bytes[1];
        return result;
    }
    void stopAndWait() noexcept override { source_->stopAndWait(); counts_.stopped = true; }
};

void checkDurations(const QString& path, double seconds)
{
    AVFormatContext* context{};
    require(avformat_open_input(&context, QFile::encodeName(path).constData(), nullptr, nullptr) == 0, "Open MP4");
    struct Guard { AVFormatContext** context; ~Guard() { avformat_close_input(context); } } guard{&context};
    require(avformat_find_stream_info(context, nullptr) >= 0, "Read MP4 timeline");
    double audio{}, video{};
    for (unsigned i = 0; i < context->nb_streams; ++i) {
        const auto* stream = context->streams[i];
        const auto duration = stream->duration * av_q2d(stream->time_base);
        if (stream->codecpar->codec_id == AV_CODEC_ID_AAC) audio = duration;
        if (stream->codecpar->codec_id == AV_CODEC_ID_H264) video = duration;
    }
    std::cout << "H.264=" << video << "s, synthetic AAC=" << audio << "s\n";
    require(std::abs(video - seconds) < .001 && std::abs(video - audio) < 1.0 / 48000, "Retain exact A/V timeline");
}

std::unique_ptr<core::FrameSource> generated(const rec::BackendRequest& request, std::chrono::milliseconds latency)
{
    const auto stride = static_cast<std::size_t>(request.region.width) * 4;
    return rec::makePollingFrameSource(request, core::FrameSourceKind::ScreenCaptureKit,
        [pixels = std::vector<std::uint8_t>(stride * request.region.height, 255), stride, latency, tick = 0]
        (rec::PixelRegion, bool) mutable -> rec::BorrowedBgraFrame {
            std::this_thread::sleep_for(latency);
            const auto shade = static_cast<std::uint8_t>(80 + ++tick % 80);
            for (std::size_t i = 0; i < pixels.size(); i += 4)
                pixels[i] = pixels[i + 1] = pixels[i + 2] = shade;
            return {pixels, stride, 0, {}};
        });
}

void record(rec::BackendRequest request, std::optional<std::chrono::milliseconds> fixture)
{
    QTemporaryDir dir;
    require(dir.isValid(), "Create private temp directory");
    media::MediaArchiveService files(dir.path(), {});
    auto staging = files.createStaging();
    std::error_code error;
    auto writer = staging.file.openWriter(error);
    require(!error && writer, "Claim temporary recording file");
    Counts counts;
    // Both native audio selections stay off. Inject generated CoreMedia
    // buffers only into the downstream worker on the same host timebase.
    auto source = fixture ? generated(request, *fixture) : mac::makeFrameSource(request, {}, {});
    require(bool(source), "Open the requested video source");
    auto video = std::make_unique<Verified>(std::move(source), counts);
    rec::BackendResult result;
    if (request.format == rec::Format::Gif) {
        result = rec::runGifRecording(request, std::move(writer), std::move(video));
    } else {
        request.systemAudio = request.microphone = true;
        auto audio = mac::makeAudio(true, true, request.maximumQueuedAudioBytes);
        std::jthread feeder([&](std::stop_token stop) {
            auto pts = CMClockGetTime(CMClockGetHostTimeClock());
            auto next = core::MediaClock::now();
            while (!stop.stop_requested()) {
                try {
                    HuhuCapture::Tests::feed(audio, false, pts, 480);
                    HuhuCapture::Tests::feed(audio, true, pts, 441);
                } catch (...) { audio.callback(false, nullptr); return; }
                pts = CMTimeAdd(pts, CMTimeMake(1, 100));
                std::this_thread::sleep_until(next += 10ms);
            }
        });
        result = rec::runSoftwareMp4Recording(request, std::move(writer), std::move(video), std::move(audio.source));
    }
    if (result.media.firstError) throw std::runtime_error(result.detail);
    require(result.media.canArchive() && counts.stopped && counts.changes >= 3, "Capture multiple changes, drain and stop");
    const bool gif = request.format == rec::Format::Gif;
    const auto inspection = gif ? media::inspectGif(staging.file.path()) : media::inspectVideo(staging.file.path());
    require(!inspection.failure && inspection.frames >= 2, "Decode entire recording");
    std::cout << (gif ? "GIF" : "MP4") << " fresh=" << counts.frames << ", changes=" << counts.changes
        << ", submitted=" << result.media.framesWritten << ", decoded=" << inspection.frames << '\n';
    if (!gif) {
        require(inspection.frames == result.media.framesWritten, "No submitted frame lost");
        require(result.durationLimitReached, "Stop at the requested limit");
        if (fixture && *fixture > 0ms) require(inspection.frames < 15, "A slow source must miss capture deadlines");
        checkDurations(staging.file.path(), std::chrono::duration<double>(request.maximumDuration).count());
    }
}
void desktop(QApplication& app)
{
    require(QGuiApplication::platformName() == QStringLiteral("cocoa") &&
        mac::desktopSessionActive() && mac::screenCaptureAuthorized(),
        "A live authorized Cocoa desktop is required");
    ColorTile tile;
    tile.resize(384, 256);
    tile.move(QPoint(40, 80));
    tile.show(); tile.raise(); tile.activateWindow();
    QWidget control(nullptr, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    control.setStyleSheet(QStringLiteral("background-color: red;"));
    control.resize(64, 48);
    control.move(tile.geometry().center() - control.rect().center());
    control.show();
    QTimer update;
    QObject::connect(&update, &QTimer::timeout, &app, [&] { ++tile.tick; tile.update(); });
    update.start(20);
    const auto settle = core::MediaClock::now() + 1000ms;
    while (core::MediaClock::now() < settle) { app.processEvents(); std::this_thread::sleep_for(2ms); }
    const auto center = mac::toPixels(mac::activeLayout(), tile.mapToGlobal(tile.rect().center()));
    const auto id = mac::windowId(control.winId());
    require(center && id, "Map visible native surfaces");
    for (const auto format : {rec::Format::Mp4, rec::Format::Gif}) {
        auto request = rec::recordingDefaults(format);
        request.cursor = request.systemAudio = request.microphone = false;
        request.region = {center->x() / 4 * 4 - 128, center->y() / 2 * 2 - 96, 256, 192};
        request.maximumDuration = 1500ms;
        request.controls = std::make_shared<core::CaptureControls>();
        auto snapshot = std::make_shared<core::CaptureControlSnapshot>();
        snapshot->surfaces.push_back({id, core::CaptureControlPlacement::Excluded});
        request.controls->snapshot.store(std::move(snapshot));
        auto work = std::async(std::launch::async, record, request, std::nullopt);
        while (work.wait_for(2ms) != std::future_status::ready) app.processEvents();
        work.get();
    }
}

void synthetic()
{
    auto request = rec::recordingDefaults(rec::Format::Mp4);
    request.systemAudio = false;
    request.region = {0, 0, 256, 192};
    request.maximumDuration = 800ms;
    record(request, 0ms);
    record(request, 90ms);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--synthetic") {
        QCoreApplication app(argc, argv);
        try { synthetic(); return 0; }
        catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
    }
    if (argc != 1) return 2;
    QApplication app(argc, argv);
    QTimer::singleShot(0, &app, [&] {
        try { desktop(app); app.exit(0); }
        catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; app.exit(1); }
    });
    return app.exec();
}
