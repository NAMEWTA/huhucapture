#include "probe.h"
#include "../scroll_page.h"
#include "app/ScrollController.h"
#include "services/capture/DesktopCapture.h"

#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QScreen>
#include <QToolButton>
#include <QWindow>

namespace HuhuCapture::Tests::Performance {
namespace {
struct Wheels final : QObject {
    QJsonArray received;
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel && event->spontaneous()) received.append(now());
        return false;
    }
};

Capture::ActionRequest prepare(Page& page, const QRect& region, Capture::DesktopCapture& source)
{
    bool ready{};
    Capture::Snapshot snapshot;
    Capture::Failure error;
    QObject listener;
    QObject::connect(&source, &Capture::DesktopCapture::initialized, &listener, [&](auto) { ready = true; });
    QObject::connect(&source, &Capture::DesktopCapture::finished, &listener,
        [&](quint64, const auto& result, const auto& failure) { snapshot = result; error = failure; });
    source.initialize();
    waitFor([&] { return ready; }, "Desktop capture did not initialize");
    require(source.capability().state == Capture::CapabilityState::Available, "Native capture unavailable");
    const auto point = page.mapToGlobal(region.center());
    QCursor::setPos(point);
    waitFor([&] { return QCursor::pos() == point; }, "Pointer outside scrolling page");

    const auto token = source.request();
    require(token, "Capture rejected");
    waitFor([&] { return !snapshot.image.isNull() || error; }, "No native capture");
    require(!error && snapshot.sourceId == token && snapshot.generation == token && snapshot.desktopOrigin &&
        snapshot.coordinates == Capture::CoordinateSpace::DesktopPixels, "Unexpected capture source");
    Capture::ActionRequest request;
    request.token = 1;
    request.action = Capture::Action::Scroll;
    request.sourceId = token;
    request.generation = token;
    request.coordinates = snapshot.coordinates;
    request.desktopRect = QRect(page.mapToGlobal(region.topLeft()), region.size());
    request.sourceRect = request.desktopRect->translated(-*snapshot.desktopOrigin);
    request.screens = snapshot.screens;
    request.image = snapshot.image.copy(request.sourceRect);
    require(request.sourceRect.contains(snapshot.cursor) &&
        request.image.convertToFormat(QImage::Format_ARGB32) == page.pixels.copy(region),
        "Native source must contain the visible page and pointer");
    return request;
}
} // namespace

void scroll(Sample& sample, bool copy)
{
    const int moves = copy ? 6 : 2;
    const QRect region(QPoint(20, 20), copy ? QSize(1280, 720) : QSize(220, 180));
    const QSize finalSize(region.width(), region.height() + moves * 24);
    Page page;
    Wheels wheels;
    page.installEventFilter(&wheels);
    page.setWindowFlag(Qt::FramelessWindowHint);
    page.resize(region.size() + QSize(60, 60));
    page.move(QGuiApplication::primaryScreen()->availableGeometry().topLeft() + QPoint(70, 70));
    page.fixedRows = copy ? region.top() + 16 : 0;
    page.show();
    page.raise();
    page.activateWindow();
    waitFor([&] { return page.windowHandle()->isExposed(); }, "Page did not appear");
    require(page.devicePixelRatioF() == 1, "The benchmark requires 100% scale");
    page.initializePixels();
    waitFor([&] { return page.contentPaints; }, "No page pixels");
    Capture::DesktopCapture source;
    const auto request = prepare(page, region, source);
    Workspace workspace;
    std::unique_ptr<Receiver> reader;
    if (copy) reader = std::make_unique<Receiver>();
    QString failure;
    int archives{};
    Application::ScrollController controller(workspace.archive, workspace.media);
    QObject::connect(&controller, &Application::ScrollController::operationFailed, &controller,
        [&](const QString& message) { failure = message; });
    QObject::connect(&controller, &Application::ScrollController::archiveChanged, &controller, [&] { ++archives; });
    require(controller.begin(request, &page), "Scroll not admitted");
    QPointer<QWidget> window;
    QPointer<QWidget> surface;
    const auto point = page.mapToGlobal(region.center());
    for (auto* widget : QApplication::topLevelWidgets()) {
        if (widget->objectName() == "scrollCaptureWindow") window = widget;
        if (widget->objectName() == "scrollStartSurface" && widget->geometry().contains(point)) surface = widget;
    }
    require(surface && window, "Scroll controls missing");
    const auto dimensions = window->findChild<QLabel*>("scrollDimensions");
    const auto stop = window->findChild<QToolButton*>("scrollStop");
    const auto output = window->findChild<QToolButton*>(copy ? "scrollCopy" : "scrollSave");
    require(dimensions && stop && output, "Missing controls");
    const auto local = surface->mapFromGlobal(point);
    QMouseEvent move(QEvent::MouseMove, local, point, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(surface, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, local, point, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    const auto started = now();
    QApplication::sendEvent(surface, &release);
    waitFor([&] {
        return !window || !failure.isEmpty() || (page.wheels >= moves &&
            dimensions->text().contains(QString::number(finalSize.height())));
    }, "Scroll did not reach requested height");
    require(failure.isEmpty() && window && controller.finish(), "Scroll interrupted");
    waitFor([&] { return !window || !failure.isEmpty() || (!stop->isEnabled() && output->isEnabled()); },
        "Worker did not release the controls");
    require(window && failure.isEmpty() && page.wheels == moves && wheels.received.size() == moves,
        "Unexpected number of native scrolls");
    const auto completed = now();
    sample.add("scroll", started, completed);
    output->click();
    const auto path = workspace.files.filePath("export.png");
    if (!copy) saveAs(window, path);
    waitFor([&] { return !failure.isEmpty() || (!controller.busy() && !workspace.media.busy()); },
        "No completion receipt");
    const auto published = now();
    require(failure.isEmpty() && !window && archives == 1, "Scroll failed to deliver one archive");
    const auto receipt = reader ? reader->result(completed) : QJsonObject{};
    sample.add("output", completed, std::max(published, receipt.value("read").toInteger()));
    const auto bytes = readFile(workspace.onlyEntry().path);
    const auto expected = page.pixels.copy(QRect(region.topLeft(), finalSize));
    const auto image = verifyImageOutput(sample, bytes, expected, path, receipt);
    require(image.size() == finalSize && image.colorSpace() == request.image.colorSpace(),
        "Unexpected scrolling dimensions or color");
    sample.metrics["wheels"] = wheels.received;
    sample.metrics["published"] = published;
    drain(controller);
    workspace.stop();
    drain(source);
}
} // namespace HuhuCapture::Tests::Performance
