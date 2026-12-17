#include "ui/qt/CapturePlacement.h"
#include "ui/qt/EditorWindow.h"
#include "platform/WindowActivation.h"

#include <QApplication>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QWindow>
#include <limits>
#include <iostream>
#include <stdexcept>

namespace capture = HuhuCapture::Capture;
namespace ui = HuhuCapture::UI::Qt;
namespace platform = HuhuCapture::Platform;
namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void settle() { QCoreApplication::sendPostedEvents(); QApplication::processEvents(); }
capture::ActionRequest desktopRequest(QScreen* screen, QPoint logical)
{
    capture::ActionRequest result;
    result.coordinates = capture::CoordinateSpace::DesktopPixels;
    capture::ScreenBinding binding;
    binding.screen = screen; binding.screenName = screen->name(); binding.screenId = 1;
    binding.screenDevicePixelRatio = screen->devicePixelRatio();
    binding.logicalGeometry = screen->geometry(); binding.logicalWorkArea = screen->availableGeometry();
    // Deliberately nonzero source origin and fractional scale exercise the
    // explicit binding math. These are test inputs, not physical-screen evidence.
    binding.sourcePixels = QRect(QPoint(2700, 1300), screen->size() * 1.5);
    binding.pixelsPerDipX = 1.5; binding.pixelsPerDipY = 1.5;
    const QPoint source = binding.sourcePixels.topLeft() + (logical - screen->geometry().topLeft()) * 1.5;
    result.sourceRect = QRect(source, QSize(160, 80));
    result.desktopRect = QRect(source - QPoint(4000, 2000), result.sourceRect.size());
    result.screens = {binding};
    result.image = QImage(result.sourceRect.size(), QImage::Format_ARGB32); result.image.fill(Qt::blue);
    return result;
}
void drawingToolbars(ui::EditorWindow& editor, const QImage& source);
void placement()
{
    auto* screen = QGuiApplication::primaryScreen(); require(screen, "The Qt platform provides an actual screen");
    const auto point = screen->availableGeometry().topLeft() + QPoint(20, 20);
    const auto request = desktopRequest(screen, point);
    const auto anchor = ui::captureAnchor(request);
    require(anchor && anchor->currentScreen() == screen && anchor->logicalSelection.topLeft().toPoint() == point,
        "Verified selection keeps the per-monitor origin");
    ui::EditorWindow editor;
    require(!editor.loadImage(request.image), "Load the selected owned pixels");
    editor.canvas()->setZoom(.25);
    require(editor.applyInitialPlacement(anchor->currentScreen(), anchor->logicalSelection.topLeft().toPoint()),
        "Verified native selection is placed while still hidden");
    require(!editor.isVisible(), "First placement never maps the editor");
    editor.show();
    settle();
    require(editor.canvas()->mapToGlobal(QPoint()) == point, "Initial image origin follows the per-monitor source binding");
    require(editor.canvas()->zoom() == 1, "Initial refit recovers from an earlier primary-screen fit when the image fits");
    drawingToolbars(editor, request.image);
    editor.move(point + QPoint(30, 40)); editor.canvas()->setZoom(.5); settle();
    const auto moved = editor.pos();
    require(!editor.applyInitialPlacement(screen, point) && editor.pos() == moved && editor.canvas()->zoom() == .5,
        "Repeated placement cannot recenter or reset a pin after the user moves or zooms it");
    auto sourceOnly = request; sourceOnly.coordinates = capture::CoordinateSpace::AuthorizedSourcePixels; sourceOnly.desktopRect.reset();
    require(!ui::captureAnchor(sourceOnly) && ui::outsideCaptureAreas(sourceOnly).isEmpty(),
        "Authorized source pixels cannot name a desktop position or a safe desktop area");
    auto stale = request; stale.screens[0].logicalGeometry.translate(1, 0);
    require(!ui::captureAnchor(stale) && ui::outsideCaptureAreas(stale).isEmpty(),
        "A changed monitor binding cannot move a new pin using stale geometry");
    auto delayed = *anchor;
    delayed.binding.logicalWorkArea.translate(1, 0);
    QWidget panel(nullptr, Qt::Tool | Qt::FramelessWindowHint);
    panel.resize(120, 80);
    panel.move(point);
    require(!ui::placeCapturePanel(panel, delayed) && panel.pos() == point,
        "A delayed result revalidates the work area before it moves");
    delayed = *anchor;
    delayed.binding.screenDevicePixelRatio += .5;
    require(!ui::placeCapturePanel(panel, delayed) && panel.pos() == point,
        "A delayed result cannot use a stale screen scale");
    delayed.binding.screen.clear();
    require(!ui::placeCapturePanel(panel, delayed) && panel.pos() == point,
        "A removed screen cannot anchor a delayed callback");
    auto malformed = request; malformed.desktopRect->setWidth(malformed.desktopRect->width() + 1);
    require(!ui::captureAnchor(malformed), "Source and physical selection extents must agree");
    malformed = request; malformed.screens[0].pixelsPerDipX = std::numeric_limits<double>::min();
    require(!ui::captureAnchor(malformed) && ui::outsideCaptureAreas(malformed).isEmpty(),
        "An unrepresentable mapping cannot overflow GUI geometry");

    const auto work = screen->availableGeometry();
    const auto corner = work.bottomRight() - QPoint(145, 95);
    const auto edgeRequest = desktopRequest(screen, corner);
    const auto edgeAnchor = ui::captureAnchor(edgeRequest);
    require(edgeAnchor && ui::placeCapturePanel(panel, *edgeAnchor), "Prepare a panel near the bottom-right edge");
    const auto safe = ui::outsideCaptureAreas(edgeRequest);
    const auto frame = panel.frameGeometry();
    const QRectF halo = edgeAnchor->logicalSelection.adjusted(-8, -8, 8, 8);
    require(work.contains(frame) && !halo.intersects(QRectF(frame)), "Panel and work area have the full safe gap");
    for (const auto& area : safe)
        require(work.contains(area) && !halo.intersects(QRectF(area)), "All candidates round inward from the capture");

    auto full = request;
    full.sourceRect = request.screens.front().sourcePixels;
    full.desktopRect = QRect(full.desktopRect->topLeft(), full.sourceRect.size());
    const auto fullAnchor = ui::captureAnchor(full);
    require(fullAnchor && ui::outsideCaptureAreas(full).isEmpty() && ui::placeCapturePanel(panel, *fullAnchor) &&
        work.contains(panel.frameGeometry()), "A full-screen selection keeps the preparation controls accessible");
}
void activationNoOp()
{
    require(platform::applyActivationToken(nullptr, {}) == platform::ActivationTokenResult::NotNeeded,
        "An absent activation token is a no-op without creating a native surface");
    if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
        QWindow window;
        require(platform::applyActivationToken(&window, QStringLiteral("test-non-wayland-only")) ==
            platform::ActivationTokenResult::NotNeeded && !window.handle(),
            "Other platform plugins never create a Wayland connection or window for a token");
    }
}

void requireCompactEditor(ui::EditorWindow& editor, const QImage& source)
{
    const auto* scroll = editor.findChild<QScrollArea*>(QStringLiteral("editorScrollArea"));
    const auto* toolbar = editor.findChild<QWidget*>(QStringLiteral("editorMainToolbar"));
    const auto* frame = scroll->widget();
    const auto bottom = frame->mapTo(&editor, QPoint(0, frame->height())).y();
    std::cout << "Frame " << frame->width() << 'x' << frame->height() << ", viewport "
              << scroll->viewport()->width() << 'x' << scroll->viewport()->height()
              << ", toolbar gap " << toolbar->mapTo(&editor, QPoint()).y() - bottom << " DIP\n" << std::flush;
    require(scroll->viewport()->height() == frame->height() &&
        scroll->viewport()->width() >= frame->width() &&
        toolbar->mapTo(&editor, QPoint()).y() == bottom + 2,
        "The actual viewport contains the entire frame and the toolbar immediately follows it");
    QImage exported;
    require(!editor.canvas()->renderExport(exported) && exported == source,
        "Fitting the window preserves all captured pixels and exports no surrounding chrome");
}

void drawingToolbars(ui::EditorWindow& editor, const QImage& source)
{
    auto* rectangle = editor.findChild<QToolButton*>(QStringLiteral("tool.rect"));
    auto* mosaic = editor.findChild<QToolButton*>(QStringLiteral("tool.mosaic"));
    const auto* main = editor.findChild<QWidget*>(QStringLiteral("editorMainToolbar"));
    const auto* style = editor.findChild<QWidget*>(QStringLiteral("editorStyleToolbar"));
    const auto* scroll = editor.findChild<QScrollArea*>(QStringLiteral("editorScrollArea"));
    require(rectangle && mosaic && main && style && scroll, "Use the actual editor tool selectors");
    const auto original = editor.geometry();
    const auto image = editor.canvas()->geometry();
    const auto origin = editor.canvas()->mapToGlobal(QPoint());
    const auto zoom = editor.canvas()->zoom();
    for (auto* button : {rectangle, mosaic, rectangle}) {
        button->click();
        settle();
        requireCompactEditor(editor, source);
        require(style->isVisible() && style->y() == main->geometry().bottom() + 3 &&
            editor.height() == original.height() + style->height() + 2,
            "The style toolbar expands below the main toolbar and releases unused wrapped rows");
        require(editor.canvas()->mapToGlobal(QPoint()) == origin && editor.canvas()->geometry() == image &&
            editor.canvas()->zoom() == zoom && !scroll->horizontalScrollBar()->maximum() &&
            !scroll->verticalScrollBar()->maximum(), "Drawing tools never squeeze or scroll a fitting image");
    }
    rectangle->click(); settle();
    require(style->isHidden() && editor.geometry() == original, "Deselecting a tool restores the compact editor");
    const auto work = editor.screen()->availableGeometry();
    editor.move(original.left(), work.bottom() - editor.height() + 1);
    settle();
    rectangle->click(); settle();
    requireCompactEditor(editor, source);
    require(work.contains(editor.frameGeometry()) && editor.canvas()->zoom() == zoom,
        "At the bottom of the display the complete editor moves up to keep the toolbar reachable");
    rectangle->click(); settle();
    editor.move(original.topLeft()); settle();
}

void mixedDpi()
{
    const auto* normal = QGuiApplication::primaryScreen();
    const auto* scaled = QGuiApplication::screens().last();
    require(normal->devicePixelRatio() == 1 && scaled->devicePixelRatio() == 1.25,
        "Exercise an actual Qt screen transition from 100% to 125%");
    QImage source(865, 750, QImage::Format_ARGB32);
    source.fill(Qt::blue);
    source.setPixelColor(source.width() - 1, source.height() - 1, Qt::red);
    ui::EditorWindow editor;
    require(!editor.loadImage(source), "The source loads on the default screen");
    editor.move(scaled->availableGeometry().topLeft() + QPoint(20, 20));
    editor.show();
    settle();
    require(editor.screen() == scaled && editor.canvas()->size() == QSize(692, 600),
        "The canvas changes to the 125% screen's DIP extent on show without a capture anchor");
    requireCompactEditor(editor, source);
    drawingToolbars(editor, source);

    editor.windowHandle()->setScreen(QGuiApplication::primaryScreen());
    editor.move(normal->availableGeometry().topLeft() + QPoint(20, 20));
    settle();
    require(editor.screen() == normal && editor.canvas()->size() == source.size(),
        "The visible canvas changes back to its 100% screen");
    requireCompactEditor(editor, source);

    editor.canvas()->setZoom(2);
    settle();
    editor.windowHandle()->setScreen(QGuiApplication::screens().last());
    editor.move(scaled->availableGeometry().topLeft() + QPoint(20, 20));
    settle();
    const auto* scroll = editor.findChild<QScrollArea*>(QStringLiteral("editorScrollArea"));
    require(editor.canvas()->zoom() == 2 && editor.canvas()->width() > scroll->viewport()->width(),
        "A DPI change keeps explicit zoom and a scrollable viewport");

    scroll->horizontalScrollBar()->setValue(100);
    scroll->verticalScrollBar()->setValue(120);
    const auto offset = scroll->widget()->pos();
    const auto viewport = scroll->viewport()->size();
    editor.canvas()->setTool(ui::EditorTool::Text);
    settle();
    require(editor.canvas()->zoom() == 2 && scroll->widget()->pos() == offset &&
        scroll->viewport()->size() == viewport,
        "Showing text options preserves explicit zoom, viewport and its scroll offsets");
    editor.hide();

    ui::EditorWindow pin;
    QImage small(100, 80, QImage::Format_ARGB32);
    small.fill(Qt::white);
    require(!pin.loadImage(small), "Load a small pin");
    pin.canvas()->setPureImageMode(true);
    pin.move(scaled->availableGeometry().topLeft() + QPoint(40, 40));
    pin.show();
    settle();
    const auto* pinScroll = pin.findChild<QScrollArea*>(QStringLiteral("editorScrollArea"));
    require(pin.screen() == scaled && pin.size() == QSize(84, 68) &&
        pinScroll->viewport()->size() == pinScroll->widget()->size(),
        "A small pure-image pin fits the frame in both dimensions at 125%");
    pin.windowHandle()->setScreen(QGuiApplication::primaryScreen());
    pin.move(normal->availableGeometry().topLeft() + QPoint(40, 40));
    settle();
    require(pin.size() == QSize(104, 84) && pinScroll->viewport()->size() == pinScroll->widget()->size(),
        "Moving a visible pure-image pin to 100% keeps the frame snug");
    pin.canvas()->setPureImageMode(false);
    settle();
    requireCompactEditor(pin, small);
    drawingToolbars(pin, small);

    ui::EditorWindow large;
    QImage tall(770, normal->availableGeometry().height(), QImage::Format_ARGB32);
    tall.fill(Qt::blue);
    require(!large.loadImage(tall), "Load a screen-height image");
    large.show(); settle();
    const auto fit = large.canvas()->zoom();
    large.canvas()->setTool(ui::EditorTool::Arrow); settle();
    requireCompactEditor(large, tall);
    require(large.canvas()->zoom() < fit && large.height() <= normal->availableGeometry().height(),
        "When both toolbars cannot fit at the original zoom, fit the full image to the work area");
    large.canvas()->setTool(ui::EditorTool::None); settle();
    requireCompactEditor(large, tall);
    require(qFuzzyCompare(large.canvas()->zoom(), fit), "Closing options restores the previous fit");
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv); QApplication::setQuitOnLastWindowClosed(false);
    try {
        if (app.arguments().contains(QStringLiteral("--mixed-dpi"))) mixedDpi();
        else { placement(); activationNoOp(); }
        std::cout << "Capture placement contracts passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
