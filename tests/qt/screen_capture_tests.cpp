#include <algorithm>
#include <array>
#include "services/capture/DesktopCapture.h"
#include "platform/DesktopPointer.h"
#ifdef Q_OS_MACOS
#include "platform/macos/MacCapture.h"
#include "platform/NativeScrollSource.h"
#include "capture/ScrollAccumulator.h"
#include "platform/macos/MacScreenLayout.h"
#include <QColorSpace>
#include <cstring>
#include <future>
#endif

#include <QApplication>
#include <QElapsedTimer>
#include <QDir>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QThread>
#include <QWidget>
#include <QWindow>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>

using namespace HuhuCapture;
namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void waitFor(const std::function<bool()>& predicate)
{
    QElapsedTimer elapsed; elapsed.start();
    // A cursor check requests a fresh native frame. Do not issue another
    // request after observing the expected position.
    while (!predicate()) {
        require(elapsed.elapsed() < 10000, "the actual capture operation completes within its test deadline");
        QCoreApplication::sendPostedEvents();
        QApplication::processEvents();
        QThread::msleep(2);
    }
}
struct Result { Capture::Snapshot source; Capture::Failure failure; };
class ColorWindow final : public QWidget {
public:
    QColor color{39, 118, 203}; int paints{};
    ColorWindow() { setWindowTitle(QStringLiteral("huhucapture actual screen readback")); resize(240, 180); }
protected:
    void paintEvent(QPaintEvent*) override { QPainter painter(this); painter.fillRect(rect(), color); ++paints; }
};
#ifdef Q_OS_MACOS
// Opt-in native test for a pre-authorized workstation. Read only an interior
// patch of our own test surface. No desktop image or frame is written to disk.
void regionalCapture()
{
    using namespace std::chrono_literals;
    namespace mac = Platform::MacOS;
    require(mac::desktopSessionActive(), "A visible macOS desktop is required");
    class Pattern final : public QWidget {
    public:
        QImage image;
        bool painted{};
        int offset{};
        Pattern() : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {}
        void paintEvent(QPaintEvent*) override
        {
            QPainter(this).drawImage(QPoint(0, -offset), image);
            painted = true;
        }
    } tile;
    tile.resize(384, 256);
    tile.move(QGuiApplication::primaryScreen()->availableGeometry().topLeft() + QPoint(40, 48));
    const auto layout = mac::activeLayout();
    const auto display = mac::displayId(tile.screen());
    const auto screen = std::find_if(layout.begin(), layout.end(), [display](const auto& s) { return s.id == display; });
    require(screen != layout.end(), "Locate the native display for the regional capture");
    tile.image = QImage(tile.size() * screen->scale, QImage::Format_ARGB32);
    tile.image.setColorSpace(QColorSpace::SRgb);
    tile.image.setDevicePixelRatio(screen->scale);
    for (int y = 0; y < tile.image.height(); ++y)
        for (int x = 0; x < tile.image.width(); ++x)
            tile.image.setPixel(x, y, (37 * x + 31 * y) % 251 < 125 ? 0xff000000u : 0xffffffffu);
    tile.show(); tile.raise(); tile.activateWindow();
    waitFor([&] { return tile.painted && tile.windowHandle()->isExposed(); });
    const auto origin = mac::toPixels(layout, tile.mapToGlobal(QPoint()));
    require(origin && mac::displayId(tile.screen()) == display, "Verify the visible test surface's native identity");
    const QRect patch((tile.image.width() - 160) / 2, (tile.image.height() - 128) / 2, 160, 128);
    const auto expected = tile.image.copy(patch);
    auto request = Recording::recordingDefaults(Recording::Format::Gif);
    request.cursor = false;
    request.region = {origin->x() + patch.x(), origin->y() + patch.y(), patch.width(), patch.height()};
    request.controls = std::make_shared<Core::CaptureControls>();
    request.controls->snapshot.store(std::make_shared<Core::CaptureControlSnapshot>());
    auto work = std::async(std::launch::async, [request, expected] {
        auto source = mac::makeFrameSource(request, {}, {});
        const auto deadline = Core::MediaClock::now() + 4s;
        Core::FrameRead sample;
        do {
            sample = source->read(deadline, {});
            if (sample.status == Core::FrameReadStatus::Failed) throw std::runtime_error(sample.detail);
            require(sample.status == Core::FrameReadStatus::Frame, "The native pattern was never presented");
            const auto frame = sample.frame.plane(0);
            require(frame.size() == std::size_t(expected.sizeInBytes()), "Tightly packed regional BGRA frame");
            if (std::memcmp(frame.data(), expected.constBits(), frame.size()) == 0) break;
            require(Core::MediaClock::now() < deadline, "The visible native pattern was obscured or misaligned");
        } while (true);
        request.controls->snapshot.store({});
        require(source->read(Core::MediaClock::now(), {}).status == Core::FrameReadStatus::Failed,
            "Closing control admission invalidates even an idle stream");
        source->stopAndWait();
        const auto retained = sample.frame.plane(0);
        require(std::memcmp(retained.data(), expected.constBits(), retained.size()) == 0,
            "Stopping the native producer does not invalidate an owned frame");
    });
    waitFor([&] { return work.wait_for(0ms) == std::future_status::ready; });
    work.get();

    // Move only the test page content, never the system pointer. Compare the
    // complete result against a single independent crop of the original page.
    const int step = 16 / screen->scale;
    const int shift = step * screen->scale;
    const auto complete = tile.image.copy(patch.adjusted(0, 0, 0, 2 * shift));
    std::atomic_int next{};
    auto scroll = std::async(std::launch::async, [&, region = request.region] {
        Platform::NativeScrollSource input(region.x, region.y, region.width, region.height);
        Capture::ScrollAccumulator joined;
        for (int index = 0; index <= 2; ++index) {
            next = index * step;
            const auto deadline = Core::MediaClock::now() + 2s;
            const auto target = complete.constBits() + index * shift * complete.bytesPerLine();
            while (true) {
                if (!input.capture()) throw std::runtime_error(input.error());
                if (input.pixels().size() == std::size_t(expected.sizeInBytes()) &&
                    std::memcmp(input.pixels().data(), target, input.pixels().size()) == 0) break;
                require(Core::MediaClock::now() < deadline, "Timed out waiting for the manual scroll frame");
                QThread::msleep(10);
            }
            if (!index) require(joined.start(input.pixels(), region.width, region.height, {}), "Initialize manual scrolling");
            else require(joined.append(input.pixels(), false) == Capture::ScrollAppend::Appended,
                "Join actual frames from the manual source");
        }
        require(joined.pixels().size() == std::size_t(complete.sizeInBytes()) &&
            std::memcmp(joined.pixels().data(), complete.constBits(), joined.pixels().size()) == 0,
            "The complete manual scroll matches the independently painted page");
    });
    waitFor([&] {
        if (tile.offset != next) { tile.offset = next; tile.repaint(); }
        return scroll.wait_for(0ms) == std::future_status::ready;
    });
    scroll.get();
}
#endif
QPoint sourcePoint(const Capture::Snapshot& snapshot, const ColorWindow& window)
{
    const auto logical = window.mapToGlobal(window.rect().center());
    for (const auto& display : snapshot.screens) {
        if (display.screen != window.windowHandle()->screen()) continue;
        const auto source = Capture::sourceFromScreenLocal(display, QPointF(logical) - display.logicalGeometry.topLeft());
        return {qFloor(source.x()), qFloor(source.y())};
    }
    throw std::runtime_error("the actual widget's native screen has one verified source binding");
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv); app.setQuitOnLastWindowClosed(false);
    try {
        const auto arguments = app.arguments();
        const bool unavailable = arguments.contains(QStringLiteral("--no-backend"));
        const auto artifactIndex = arguments.indexOf(QStringLiteral("--artifacts"));
        const QString artifacts = artifactIndex >= 0 && artifactIndex + 1 < arguments.size() ? arguments[artifactIndex + 1] : QString();
        if (arguments.contains(QStringLiteral("--mac-snapshot-benchmark")))
            require(artifacts.isEmpty(), "Benchmark screenshots cannot be written to disk");
        if (!artifacts.isEmpty()) require(QDir().mkpath(artifacts), "create the actual native readback artifact folder");
        const auto platform = QGuiApplication::platformName();
        if (unavailable) require(platform == QStringLiteral("offscreen") || platform == QStringLiteral("minimal"),
            "the unavailable test runs on an actual non-desktop QPA");
        else require(platform == QStringLiteral("windows") || platform == QStringLiteral("xcb") || platform == QStringLiteral("cocoa"),
            "native capture validation requires an actual Windows, macOS or X11 desktop");
        Capture::DesktopCapture service;
        bool initialized = false, stopped = false;
        Capture::Capability capability;
        std::map<quint64, Result> results;
        QObject::connect(&service, &Capture::DesktopCapture::initialized, &service,
            [&](const auto& value) { require(!initialized, "capture initializes once"); capability = value; initialized = true; });
        QObject::connect(&service, &Capture::DesktopCapture::finished, &service,
            [&](quint64 token, const auto& image, const auto& error) {
                require(!results.contains(token), "one actual screen request completes once"); results.emplace(token, Result{image, error});
            });
        QObject::connect(&service, &Capture::DesktopCapture::shutdownFinished, &service,
            [&] { require(!stopped, "native resources drain once"); stopped = true; });
        service.initialize(); waitFor([&] { return initialized; });
        if (unavailable) {
            require(!capability.canRequest() && !capability.reason.isEmpty(),
                "offscreen QPA cannot advertise a synthetic desktop source");
            require(service.request() == 0 && results.empty(),
                "unavailable capture rejects admission and publishes no placeholder pixels");
            service.shutdown(); require(service.request() == 0, "shutdown closes capture admission immediately"); waitFor([&] { return stopped; });
            std::cout << "PASS actual unsupported-QPA capture refusal and asynchronous worker shutdown\n"; return 0;
        }
#ifdef Q_OS_MACOS
        if (arguments.contains(QStringLiteral("--expect-permission-denied"))) {
            require(capability.state == Capture::CapabilityState::RequiresPermission && capability.canRequest(),
                "the ungranted screen permission only gates actual user requests");
            const auto token = service.request();
            require(token != 0, "the explicit permission request was admitted");
            waitFor([&] { return results.contains(token); });
            const auto& result = results.at(token);
            require(result.failure.code == Capture::Failure::Code::Denied && !result.failure.detail.isEmpty() &&
                result.source.image.isNull() && result.source.screens.isEmpty(), "denied request publishes no desktop data");
            service.shutdown(); waitFor([&] { return stopped; });
            std::cout << "PASS denied macOS screen permission and drained capture worker\n";
            return 0;
        }
#endif
        require(capability.state == Capture::CapabilityState::Available,
            "the actual native desktop capture is initialized and already authorized");
#ifdef Q_OS_MACOS
        if (arguments.contains(QStringLiteral("--mac-region-only"))) {
            regionalCapture();
            service.shutdown(); waitFor([&] { return stopped; });
            std::cout << "PASS 20480 exact regional pixels, control invalidation, stream drain and two manual scroll joins\n";
            return 0;
        }
#endif
        ColorWindow window;
#ifdef Q_OS_MACOS
        // Black and white are invariant under P3-to-sRGB display conversion.
        // Keep the same exact-pixel assertions on wide-gamut displays.
        window.color = Qt::white;
#endif
        auto* display = QGuiApplication::primaryScreen(); require(display, "the real desktop has a screen");
        window.move(display->availableGeometry().center() - QPoint(window.width() / 2, window.height() / 2)); window.show(); window.raise();
        waitFor([&] { return window.windowHandle() && window.windowHandle()->isExposed() && window.paints > 0; });
        const auto capture = [&]() {
            const auto token = service.request(); waitFor([&] { return results.contains(token); });
            const auto result = std::move(results.at(token));
            results.erase(token); // Never retain a desktop-sized image for every benchmark iteration.
            if (result.failure) std::cerr << "CAPTURE " << static_cast<int>(result.failure.code) << ' ' << result.failure.nativeCode << ' ' << result.failure.detail.toStdString() << '\n';
            require(!result.failure && !result.source.image.isNull(), "the real backend supplies complete owned pixels");
            require(result.source.coordinates == Capture::CoordinateSpace::DesktopPixels && result.source.desktopOrigin &&
                result.source.image.devicePixelRatio() == 1 && !result.source.screens.isEmpty(), "native pixels have a verified origin and per-screen identity");
            return result.source;
        };
        // Exposed/paint completion precedes compositor presentation. Observe the
        // actual readback, with a bounded retry, rather than assuming a delay or
        // replacing any native pixels with the fixture's application rendering.
        Capture::Snapshot first;
        QElapsedTimer presentation; presentation.start();
        do {
            first = capture();
            if (first.image.pixelColor(sourcePoint(first, window)) == window.color) break;
            QApplication::processEvents();
        } while (presentation.elapsed() < 5000);
        require(first.image.pixelColor(sourcePoint(first, window)) == window.color, "native readback contains the visible Qt window's actual pixel color");
        if (!artifacts.isEmpty()) require(first.image.save(QDir(artifacts).filePath(QStringLiteral("native-desktop.png")), "PNG"),
            "write the actual captured native desktop as a reviewable artifact");
        require(first.sourceId && first.generation, "the actual published source has a nonzero identity and generation");
        require(!first.windows.isEmpty(), "the real backend supplies visible window candidates");
        const auto initialPixel = first.image.pixelColor(sourcePoint(first, window));
#ifdef Q_OS_MACOS
        window.color = Qt::black;
#else
        window.color = QColor(190, 61, 92);
#endif
        const auto oldPaints = window.paints; window.update();
        waitFor([&] { return window.paints > oldPaints; });
        Capture::Snapshot second;
        presentation.restart();
        do {
            second = capture();
            if (second.image.pixelColor(sourcePoint(second, window)) == window.color) break;
            QApplication::processEvents();
        } while (presentation.elapsed() < 5000);
        require(second.image.pixelColor(sourcePoint(second, window)) == window.color, "a later real native frame sees the updated visible window");
        require(first.image.pixelColor(sourcePoint(first, window)) == initialPixel && first.sourceId != second.sourceId,
            "reused native buffers cannot mutate a published frozen image");
#ifdef Q_OS_MACOS
        if (arguments.contains(QStringLiteral("--mac-snapshot-benchmark"))) {
            // Measure the actual service separately from key dispatch and UI.
            // Do not record images, move the pointer or change the pasteboard.
            first = {}; second = {};
            std::array<qint64, 50> timings{};
            QSize size;
            for (auto& latency : timings) {
                QElapsedTimer timer;
                timer.start();
                auto frame = capture();
                latency = timer.nsecsElapsed();
                size = frame.image.size();
                require(frame.image.pixelColor(sourcePoint(frame, window)) == window.color, "Test tile obscured");
            }
            std::sort(timings.begin(), timings.end());
            service.shutdown();
            waitFor([&] { return stopped; });
            std::cout << "PASS native snapshots n=50 size=" << size.width() << "x" << size.height()
                      << " median_ms=" << (timings[24] + timings[25]) / 2e6
                      << " p95_ms=" << timings[47] / 1e6 << " max_ms=" << timings.back() / 1e6 << '\n';
            return 0;
        }
#endif
        // Native pointer movement is the shared platform action used by the
        // final CaptureWindow. Verify its actual position by another readback.
        const auto target = sourcePoint(second, window);
        require(Platform::requestDesktopPointerMove(target + *second.desktopOrigin),
            "the actual platform accepts the native source-pixel cursor request");
        waitFor([&] { return capture().cursor == target; });
        require(Platform::requestDesktopPointerMove(second.cursor + *second.desktopOrigin),
            "restore the original actual native cursor position");
        waitFor([&] { return capture().cursor == second.cursor; });
        const auto cancelled = service.request();
        const auto busy = service.request();
        service.cancel(cancelled);
        waitFor([&] { return results.contains(cancelled); });
        require(results.at(cancelled).failure.code == Capture::Failure::Code::Cancelled && results.at(cancelled).source.image.isNull(),
            "cancelled native readback never publishes its late pixels");
        require(busy == 0, "a concurrent source request is rejected before it can reuse the active readback buffer");
        // Cancellation may be delivered while the native worker is still
        // releasing its resources. New admission stays closed until that real
        // drain completes; a terminal notification alone is not an idle state.
        waitFor([&] { return !service.busy(); });
        const auto closing = service.request();
        require(closing != 0, "the drained native worker accepts the shutdown test request");
        service.shutdown(); require(service.request() == 0, "shutdown closes capture admission immediately"); waitFor([&] { return stopped; });
        require(results.contains(closing) && results.at(closing).failure.code == Capture::Failure::Code::Cancelled,
            "shutdown reports cancellation before actual native worker resource release");
        std::cout << "PASS actual native capture, per-screen mapping, owned repeated frames, cursor movement, source supersession and cancellation/drain\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << "FAIL " << error.what() << '\n'; return 1; }
}
