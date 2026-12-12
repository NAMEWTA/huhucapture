#include "probe.h"
#include "app/DesktopApplication.h"
#include "app/SettingsController.h"
#include "fixtures/qr/qr-image.h"
#include "ui/qt/CaptureWindow.h"
#include "ui/qt/EditorWindow.h"

#include <QColorSpace>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <xcb/xcb_keysyms.h>
#include <xcb/xtest.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#endif

namespace HuhuCapture::Tests::Performance {
namespace {
namespace app = Application;
namespace cap = Capture;
namespace ui = UI::Qt;

void trigger()
{
#ifdef Q_OS_WIN
    INPUT input[2]{};
    input[0].type = input[1].type = INPUT_KEYBOARD;
    input[0].ki.wVk = input[1].ki.wVk = VK_F1;
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;
    require(SendInput(2, input, sizeof(INPUT)) == 2, "Unable to send F1");
#else
    std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection(xcb_connect(nullptr, nullptr), xcb_disconnect);
    require(connection && !xcb_connection_has_error(connection.get()), "No X server");
    std::unique_ptr<xcb_key_symbols_t, decltype(&xcb_key_symbols_free)> symbols(
        xcb_key_symbols_alloc(connection.get()), xcb_key_symbols_free);
    require(bool(symbols), "No X keyboard map");
    std::unique_ptr<xcb_keycode_t, decltype(&std::free)> key(
        xcb_key_symbols_get_keycode(symbols.get(), XKB_KEY_F1), std::free);
    require(key && *key, "No F1 binding");
    for (const auto type : {XCB_KEY_PRESS, XCB_KEY_RELEASE}) {
        const auto input = xcb_test_fake_input_checked(connection.get(), type, *key, XCB_CURRENT_TIME,
            XCB_WINDOW_NONE, 0, 0, 0);
        std::unique_ptr<xcb_generic_error_t, decltype(&std::free)> error(
            xcb_request_check(connection.get(), input), std::free);
        require(!error && !xcb_connection_has_error(connection.get()), "Unable to send F1");
    }
#endif
}

QImage pattern(const QString& scenario)
{
    if (scenario == "desktop") {
        const auto qr = TestQrFixtures::render(TestQrFixtures::fixture("utf8"), 0, false, 12);
        const auto view = qr.view();
        // The decoder fixture has transparent ink. Screens are opaque.
        return QImage(view.bgra.data(), view.width, view.height, qsizetype(view.stride), QImage::Format_ARGB32)
            .convertToFormat(QImage::Format_RGB32);
    }
    if (scenario.startsWith("record-")) {
        QImage image(3840, 2160, QImage::Format_ARGB32);
        QPainter painter(&image);
        for (int row = 0; row < 60; ++row)
            painter.fillRect(0, row * 36, 3840, 36, QColor(40, 60 + row * 3, 110));
        painter.end();
        return image;
    }
    if (scenario == "copy-4k") {
        QImage image(3840, 2160, QImage::Format_ARGB32);
        // Fixed high-entropy input. Never reuse an earlier compressed stream.
        quint32 state = 0x31415926;
        for (int y = 0; y < image.height(); ++y) {
            auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                row[x] = state | 0xff000000;
            }
        }
        return image;
    }
    QImage image(1920, 1080, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    for (int row = 0; row < 30; ++row) {
        painter.fillRect(0, row * 36, 1920, 35, QColor(238 + row % 8, 244, 251));
        painter.drawText(30, row * 36 + 23, QStringLiteral("huhucapture %1    测试文本    https://example.invalid").arg(row));
    }
    painter.end();
    return image;
}

void expose(QLabel& fixture, const QImage& pixels)
{
    const auto* screen = QGuiApplication::primaryScreen();
    require(screen && screen->size().expandedTo(pixels.size()) == screen->size() &&
        screen->devicePixelRatio() == 1, "A large enough 100% scale desktop is required");
    fixture.setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    fixture.setPixmap(QPixmap::fromImage(pixels));
    fixture.resize(pixels.size());
    fixture.move(screen->geometry().topLeft() + QPoint((screen->size().width() - pixels.width()) / 2,
        (screen->size().height() - pixels.height()) / 2));
    fixture.show();
    fixture.raise();
    fixture.activateWindow();
    waitFor([&] { return fixture.windowHandle()->isExposed(); }, "Test page not exposed");
    QGuiApplication::sync();
}

struct Host {
    QTemporaryDir files;
    app::DesktopApplicationPaths paths;
    QString failure;
    int closed{}, exits{}, code{-1};
    cap::CaptureSession* session{};
    ui::CaptureWindow* window{};
    std::unique_ptr<app::DesktopApplication> instance;

    explicit Host(bool oneShot)
    {
        require(files.isValid(), "No private application paths");
        paths.settingsFile = files.filePath("config/config.json");
        paths.dataDirectory = files.filePath("data");
        paths.archiveDirectory = files.filePath("archive");
        paths.runtimeDirectory = files.filePath("runtime");
        paths.persistentExecutable = QApplication::applicationFilePath();
        require(QDir().mkpath(paths.runtimeDirectory), "No private IPC directory");
        QFile::setPermissions(paths.runtimeDirectory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        instance = std::make_unique<app::DesktopApplication>(paths);
        QObject::connect(instance.get(), &app::DesktopApplication::operationFailed, instance.get(),
            [&](const QString& text) { failure = text; });
        QObject::connect(instance.get(), &app::DesktopApplication::exitReady, instance.get(),
            [&](int status) { code = status; ++exits; });
        Core::StartupRequest request;
        request.oneShot = oneShot;
        request.background = !oneShot;
        require(instance->start(request), "Application startup rejected");
        waitFor([&] { return instance->ready() || exits; }, "Application not ready");
        session = instance->findChild<cap::CaptureSession*>();
        window = instance->findChild<ui::CaptureWindow*>();
        require(session && window && failure.isEmpty(), "Capture controls not ready");
        QObject::connect(window, &ui::CaptureWindow::closed, instance.get(), [&] { ++closed; });
    }

    void select(const QRect& region)
    {
        session->pointerPress(region.topLeft());
        const auto end = region.topLeft() + QPoint(region.width(), region.height());
        session->pointerMove(end);
        session->pointerRelease(end, false);
        const auto bounds = session->selection().bounds();
        require(session->stage() == cap::Stage::Adjusting && bounds.left == region.x() &&
            bounds.top == region.y() && bounds.right == end.x() && bounds.bottom == end.y(), "Wrong selection");
        QGuiApplication::sync();
    }

    void ready()
    {
        waitFor([&] { return (session->stage() == cap::Stage::Selecting && window->visible()) || !failure.isEmpty(); },
            "No visible desktop capture");
        require(failure.isEmpty(), "Desktop capture failed");
        QGuiApplication::sync();
    }

    qint64 stop()
    {
        if (!exits) instance->requestExit();
        waitFor([&] {
            for (auto* view : QApplication::topLevelWidgets()) {
                if (view->objectName() == "applicationClipboardOwner" && view->isVisible()) {
                    auto* leave = view->findChild<QPushButton*>("applicationExit");
                    require(leave, "Missing clipboard owner exit");
                    leave->click();
                }
            }
            return exits;
        }, "Application failed to exit");
        require(exits == 1 && !code && failure.isEmpty(), "Application failed");
        instance.reset();
        return now();
    }
};
} // namespace

void desktop(Sample& sample, const QString& scenario, qint64 entered)
{
    const bool cold = scenario == "startup";
    const bool direct = scenario.startsWith("copy-");
    const bool recording = scenario.startsWith("record-");
    if (cold) {
        const auto setup = now();
        QImage pixels(300, 180, QImage::Format_ARGB32);
        pixels.fill(Qt::white);
        QPainter painter(&pixels);
        painter.fillRect(5, 7, 140, 95, QColor(27, 116, 196));
        painter.end();
        QLabel fixture;
        expose(fixture, pixels);
        const auto request = now();
        Host host(true);
        host.ready();
        const auto frame = now();
        const auto& snapshot = host.session->snapshot();
        require(snapshot.desktopOrigin.has_value(), "No desktop origin");
        const QRect region(fixture.mapToGlobal(QPoint()) - *snapshot.desktopOrigin, pixels.size());
        host.select(region);
        sample.add("runtime", entered, setup);
        sample.add("startup", request, frame);
        sample.add("select", frame, now());
        const auto expected = pixelDigest(pixels);
        require(pixelDigest(snapshot.image.copy(region)) == expected, "Wrong one-shot capture");
        sample.metrics["result"] = expected;
        sample.metrics["fixture_ns"] = request - setup;
        host.session->cancel();
        host.stop();
        return;
    }
    Host host(false);
    auto* settings = host.instance->findChild<app::SettingsController*>();
    require(settings, "No settings controller");
    waitFor([&] { return settings->captureShortcutAvailable(); }, "Default hotkey unavailable");
    auto pixels = pattern(scenario);
    // DesktopSnapshot tags screen pixels as sRGB. Include that independent
    // expectation in the final PNG comparison as well as the byte checks.
    if (direct) pixels.setColorSpace(QColorSpace::SRgb);
    QLabel fixture;
    expose(fixture, pixels);

    const auto select = [&](bool hotkey) {
        const auto started = now();
        if (hotkey) trigger();
        else require(host.instance->activate({}), "Capture activation rejected");
        host.ready();
        const auto frame = now();
        const auto& snapshot = host.session->snapshot();
        require(snapshot.desktopOrigin.has_value(), "No desktop origin");
        const QRect full(fixture.mapToGlobal(QPoint()) - *snapshot.desktopOrigin, pixels.size());
        const auto region = scenario.startsWith("record-region") ? QRect(full.topLeft(), QSize(640, 360)) : full;
        host.select(region);
        if (!direct && !recording) {
            sample.add("capture", started, frame);
            sample.add("select", frame, now());
        }
        require(pixelDigest(snapshot.image.copy(full)) == pixelDigest(pixels), "Wrong native pixels");
    };
    select(true);
    if (recording) {
        require(host.session->request(cap::Action::Record), "Recording action rejected");
        record(sample, scenario, *host.instance, fixture, host.paths.archiveDirectory);
        host.stop();
        return;
    }
    if (direct) {
        Receiver reader;
        qint64 imageReady{};
        QObject listener;
        QObject::connect(host.session, &cap::CaptureSession::actionRequested, &listener,
            [&](const auto&) { imageReady = now(); });
        const auto started = now();
        const auto token = host.session->request(cap::Action::Clipboard);
        require(token != 0, "Copy rejected");
        waitFor([&] { return host.closed || !host.failure.isEmpty(); }, "No archive and clipboard receipt");
        const auto published = now();
        require(host.closed == 1 && host.failure.isEmpty(), "Unexpected copy result");
        const auto receipt = reader.result(imageReady);
        sample.add("selection-copy", started, imageReady);
        sample.add("archive-publish-read", imageReady, std::max(published, receipt["read"].toInteger()));
        const auto entries = Media::MediaArchiveService(host.paths.archiveDirectory).list();
        require(!entries.failure && entries.entries.size() == 1, "Wrong number of new archives");
        const auto bytes = readFile(entries.entries.front().path);
        verifyImageOutput(sample, bytes, pixels, {}, receipt);
        sample.metrics["token"] = qint64(token);
        sample.metrics["published"] = published;
        host.stop();
        return;
    }
    QPointer<ui::EditorWindow> pin;
    auto* workspace = host.instance->findChild<app::MediaWorkspace*>();
    require(workspace, "Media workspace missing");
    QObject listener;
    QObject::connect(workspace, &app::MediaWorkspace::editorOpened, &listener, [&](auto* editor) { pin = editor; });
    const auto pinStart = now();
    require(host.session->request(cap::Action::Pin), "Pin rejected");
    waitFor([&] { return host.closed && pin && pin->isVisible(); }, "Pin did not appear");
    QGuiApplication::sync();
    const auto pinned = now();
    require(pixelDigest(pin->canvas()->originalImage()) == pixelDigest(pixels), "Wrong pinned image");
    sample.add("pin", pinStart, pinned);
    const auto moving = now();
    const auto target = pin->pos() + QPoint(18, 12);
    pin->move(target);
    QGuiApplication::sync();
    require(pin->pos() == target, "Pin failed to move");
    pin->close();
    waitFor([&] { return !pin; }, "Pin failed to close");
    sample.add("move-close", moving, now());
    select(false);
    Receiver reader("text");
    const auto qrStart = now();
    require(host.session->request(cap::Action::Qr), "QR rejected");
    QPushButton* copy{};
    waitFor([&] {
        for (auto* w : QApplication::topLevelWidgets())
            if (w->objectName() == "qrResultWindow" && w->isVisible()) copy = w->findChild<QPushButton*>("qrCopy");
        return copy;
    }, "No QR result");
    require(copy->isEnabled(), "QR unreadable");
    copy->click();
    waitFor([&] { return host.closed == 2; }, "QR publication incomplete");
    const auto closed = now();
    const auto result = reader.result(qrStart);
    sample.metrics["receiver"] = result;
    sample.add("qr", qrStart, std::max(closed, result["read"].toInteger()));
    const auto expected = TestQrFixtures::fixture("utf8").text;
    require(result["text"] == QString::fromUtf16(expected.data(), qsizetype(expected.size())), "Wrong decoded QR");
    sample.metrics["result"] = digest(result["text"].toString().toUtf8());
    const auto exit = now();
    sample.add("exit", exit, host.stop());
}
} // namespace HuhuCapture::Tests::Performance
