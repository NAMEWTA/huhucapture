#include "probe.h"
#include "app/DesktopApplication.h"
#include "app/RecordingController.h"
#include "services/media/GifInspection.h"
#include "services/media/VideoInspection.h"
#include "ui/qt/HistoryWindow.h"
#include "ui/qt/RecordingWindow.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QToolButton>
#include <future>

namespace HuhuCapture::Tests::Performance {
namespace {
namespace ui = UI::Qt;

// The same 640 x 360 area changes in both the full desktop and region jobs.
// The other pixels stay fixed. Animate from elapsed time, never encoder progress.
class Page final : public QWidget {
public:
    explicit Page(QWidget& parent) : QWidget(&parent)
    {
        setFixedSize(640, 360);
        show();
    }

    void advance(int frame, int count)
    {
        const int phase = frame * 4 / count;
        if (phase == 1) QCursor::setPos(mapToGlobal(QPoint((frame * 7) % width(), height() / 2)));
        if (phase >= 2) {
            offset_ = (frame * 3) % 48;
            color_ = phase == 2 ? QColor(60, 80, 145) : QColor::fromHsv(frame * 23 % 360, 180, 230);
            repaint();
        }
    }

private:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), color_);
        for (int y = -offset_; y < height(); y += 48)
            painter.fillRect(10, y, width() - 20, 24, QColor(250, 240, 160));
    }
    int offset_{};
    QColor color_{60, 80, 145};
};

QByteArray fileHash(const QString& path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(file.open(QIODevice::ReadOnly) && hash.addData(&file) && file.error() == QFile::NoError,
        "Cannot hash recording");
    return hash.result();
}
} // namespace

void record(Sample& sample, const QString& scenario, Application::DesktopApplication& app,
    QWidget& fixture, const QString& directory)
{
    const bool diagnostic = scenario.endsWith("-short");
    const auto name = diagnostic ? scenario.chopped(6) : scenario;
    const bool gif = name == "record-gif";
    require(gif || name == "record-mp4" || name == "record-region", "Unknown recording variant");
    const QSize expected = name == "record-region" ? QSize(640, 360) : fixture.size();
    auto* controller = app.findChild<Application::RecordingController*>();
    auto* workspace = app.findChild<Application::MediaWorkspace*>();
    require(controller && workspace, "Missing recording services");
    QPointer<ui::RecordingWindow> view;
    waitFor([&] {
        for (auto* window : QApplication::topLevelWidgets())
            if ((view = qobject_cast<ui::RecordingWindow*>(window)) && view->isVisible()) return true;
        return false;
    }, "No recording toolbar");
    QString failure;
    QObject listener;
    QObject::connect(controller, &Application::RecordingController::operationFailed, &listener,
        [&](const auto& error) { failure = error; qWarning() << error; });
    const auto click = [&](const QString& button) {
        auto* control = view ? view->findChild<QToolButton*>(button) : nullptr;
        require(control && control->isEnabled() && control->isVisible(), "Unavailable recording control");
        control->click();
    };
    if (gif) click("recordingGif");
    else if (view->options().systemAudio) click("video.recordSystem");
    const auto options = view->options();
    require(!options.systemAudio && !options.microphone &&
        options.format == (gif ? Recording::Format::Gif : Recording::Format::Mp4), "Wrong recording options");
    Page page(fixture);
    QCursor::setPos(page.mapToGlobal(QPoint(30, 40)));
    QGuiApplication::sync();
    Receiver reader("file");
    QTemporaryDir output;
    require(output.isValid(), "Cannot create recording export directory");
    const auto exported = output.filePath(gif ? "copy.gif" : "copy.mp4");
    const auto* status = view->findChild<QLabel*>("recordingStatus");
    const auto* controls = view->findChild<QWidget*>("recordingControls");
    require(status && controls, "No recording status");
    const auto start = now();
    click("video.startRecord");
    waitFor([&] { return !failure.isEmpty() || (view && status->text().isEmpty() && !controls->isHidden()); },
        "Recorder not ready");
    require(failure.isEmpty() && view, "Recorder preparation failed");
    const auto ready = now();
    const auto hidden = view->hiddenForCapture();
    sample.add("recorder-ready", start, ready);
    const int duration = diagnostic ? 3000 : 60000;
    constexpr int period = 50;
    const int ticks = duration / period;
    constexpr qint64 interval = period * 1000000LL;
    int frame{}, late{};
    qint64 maxDelay{};
    QTimer timer;
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    QEventLoop loop;
    // Wait for each absolute deadline. A delayed producer must not silently
    // omit a source update, or shift all remaining deadlines by its delay.
    const auto schedule = [&] {
        const auto remaining = ready + (frame + 1) * interval - now();
        timer.start(int(std::max<qint64>(0, (remaining + 999999) / 1000000)));
    };
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        if (!failure.isEmpty() || !view) { loop.quit(); return; }
        const auto delay = now() - ready - (frame + 1) * interval;
        if (delay < 0) { schedule(); return; }
        if (delay >= interval) ++late;
        maxDelay = std::max(maxDelay, delay);
        if (++frame == ticks) { loop.quit(); return; }
        page.advance(frame, ticks);
        schedule();
    });
    schedule();
    loop.exec();
    timer.stop();
    require(frame == ticks && failure.isEmpty() && view && hidden == view->hiddenForCapture(), "Recording interrupted");
    const auto stop = now();
    const auto ended = ready + duration * 1000000LL;
    require(stop >= ended, "Recording stopped early");
    if (stop > ended) sample.add("source-overrun", ended, stop);
    if (hidden) {
        require(app.activate(Core::StartupRequest{.action = Core::StartupAction::FinishCapture}),
            "External recording stop rejected");
        saveAs(view, exported, 120000);
    } else click("video.stopClipboard");
    waitFor([&] { return !failure.isEmpty() || (!controller->busy() && !workspace->busy()); },
        "Recording not finalized", 120000);
    require(failure.isEmpty(), "Recording output failed");
    const auto finalized = now();
    auto copyStarted = stop;
    if (hidden) {
        auto* history = workspace->openHistory();
        require(history, "History not available");
        waitFor([&] { return !history->loading() && history->entryCount() == 1; }, "Missing recording in history");
        history->selectEntry(0);
        copyStarted = now();
        require(history->requestCommand(ui::HistoryCommand::Copy), "Recording copy rejected");
        waitFor([&] { return !history->commandPending() && !workspace->busy(); }, "Recording copy did not finish", 120000);
    }
    const auto published = now();
    const auto receipt = reader.result(copyStarted);
    sample.add(hidden ? "stop-save" : "stop-copy", stop, finalized);
    const auto received = std::max(published, receipt["read"].toInteger());
    if (hidden) sample.add("history-copy", finalized, received);
    else if (received > finalized) sample.add("read", finalized, received);
    const auto list = Media::MediaArchiveService(directory).list();
    require(!list.failure && list.entries.size() == 1, "Unexpected number of recordings");
    const auto& entry = list.entries.front();
    require(entry.kind == (gif ? Media::Kind::Gif : Media::Kind::Mp4) && receipt["path"] == entry.path,
        "Received a different file");
    if (hidden) require(fileHash(exported) == fileHash(entry.path), "Export differs from original");
    const auto checked = std::async(std::launch::async, [gif, path = entry.path] {
        return gif ? Media::inspectGif(path) : Media::inspectVideo(path);
    }).get();
    // Fewer than three images cannot even represent the static, scrolling
    // and recolored phases. Full cadence and playback still need separate review.
    require(!checked.failure && checked.dimensions == expected && checked.frames >= 3, "Invalid recording");
    sample.metrics = {{"result", name + (hidden ? "-save-history" : "-copy")}, {"bytes", QFileInfo(entry.path).size()},
        {"content_ns", stop - ready}, {"frames", qint64(checked.frames)}, {"width", checked.dimensions.width()},
        {"height", checked.dimensions.height()}, {"source_ticks", frame}, {"source_late_ticks", late},
        {"source_max_delay_ns", maxDelay}, {"archive", entry.path}, {"receiver", receipt}};
}
} // namespace HuhuCapture::Tests::Performance
