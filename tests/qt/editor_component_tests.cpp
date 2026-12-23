#include "ui/qt/EditorWindow.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <future>
#include <QFontInfo>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineF>
#include <QListView>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QThread>
#include <QToolButton>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace HuhuCapture;
namespace UIQ = HuhuCapture::UI::Qt;

namespace {
void require(bool value, const std::string& message)
{
    if (!value) throw std::runtime_error(message);
}
void settle() { QCoreApplication::sendPostedEvents(); QApplication::processEvents(); }
void waitUntil(const std::function<bool()>& predicate, const char* message)
{
    QElapsedTimer timer; timer.start();
    while (!predicate() && timer.elapsed() < 1500) { settle(); QThread::msleep(5); }
    require(predicate(), message);
}
void show(QWidget& widget)
{
    widget.show(); widget.raise(); widget.activateWindow(); widget.setFocus(); settle();
}
QString text(QStringView key)
{
    if (key == u"annotation.title") return QStringLiteral("Annotations");
    if (key == u"annotation.empty") return QStringLiteral("No note");
    if (key == u"annotation.placeholder") return QStringLiteral("Write the complete note");
    if (key == u"annotation.edit") return QStringLiteral("Note");
    if (key == u"annotation.remove") return QStringLiteral("Delete");
    if (key == u"annotation.collapse") return QStringLiteral("Hide");
    if (key == u"cap.mark") return QStringLiteral("Annotate Image");
    return key.toString();
}
QImage pixels(QSize size = {640, 400})
{
    QImage image(size, QImage::Format_ARGB32);
    for (int y = 0; y < size.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < size.width(); ++x)
            row[x] = qRgba(x % 251, y % 251, (x * 3 + y * 5) % 251, 80 + (x + y) % 176);
    }
    return image;
}
bool sameBytes(const QImage& a, const QImage& b)
{
    if (a.size() != b.size() || a.format() != b.format()) return false;
    for (int y = 0; y < a.height(); ++y)
        if (std::memcmp(a.constScanLine(y), b.constScanLine(y), static_cast<std::size_t>(a.width()) * 4) != 0) return false;
    return true;
}
void sendMouse(QWidget& target, QEvent::Type type, QPointF local, Qt::MouseButton button,
    Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const QPointF global = QPointF(target.mapToGlobal(local.toPoint())) + local - QPointF(local.toPoint());
    QMouseEvent event(type, local, QPointF(target.mapTo(target.window(), local.toPoint())), global, button, buttons, modifiers);
    QApplication::sendEvent(&target, &event);
}
void press(UIQ::EditorCanvas& canvas, QPointF source, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{ sendMouse(canvas, QEvent::MouseButtonPress, canvas.sourceToView(source), Qt::LeftButton, Qt::LeftButton, modifiers); }
void move(UIQ::EditorCanvas& canvas, QPointF source, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{ sendMouse(canvas, QEvent::MouseMove, canvas.sourceToView(source), Qt::NoButton, Qt::LeftButton, modifiers); }
void release(UIQ::EditorCanvas& canvas, QPointF source, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{ sendMouse(canvas, QEvent::MouseButtonRelease, canvas.sourceToView(source), Qt::LeftButton, Qt::NoButton, modifiers); settle(); }
void drag(UIQ::EditorCanvas& canvas, QPointF from, QPointF to, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{ press(canvas, from, modifiers); move(canvas, to, modifiers); release(canvas, to, modifiers); }
void click(UIQ::EditorCanvas& canvas, QPointF source) { press(canvas, source); release(canvas, source); }
void key(QWidget& target, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QKeyEvent press(QEvent::KeyPress, code, modifiers); QApplication::sendEvent(&target, &press);
    QKeyEvent release(QEvent::KeyRelease, code, modifiers); QApplication::sendEvent(&target, &release);
    settle();
}
void commit(QPlainTextEdit& target, const QString& value)
{
    QInputMethodEvent event;
    event.setCommitString(value);
    QApplication::sendEvent(&target, &event);
    settle();
}
void wheel(UIQ::EditorCanvas& canvas, QPointF source)
{
    const auto local = canvas.sourceToView(source);
    QWheelEvent event(local, canvas.mapToGlobal(local.toPoint()), {}, {0, 120},
        Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&canvas, &event);
    settle();
}
void save(const QImage& image, const QString& directory, const QString& name)
{
    if (!directory.isEmpty()) require(image.save(QDir(directory).filePath(name)), "PNG artifact failed: " + name.toStdString());
}
void load(UIQ::EditorCanvas& canvas, const QImage& image)
{
    canvas.setTranslator(text);
    require(!canvas.loadImage(image), "load owned image");
    show(canvas);
}
void load(UIQ::EditorWindow& window, const QImage& image)
{
    window.setTranslator(text);
    require(!window.loadImage(image), "load window image");
    show(window);
}

void sourceOwnershipAndScale()
{
    auto source = pixels({360, 220});
    auto original = source.copy();
    source.setDevicePixelRatio(2);
    UIQ::EditorCanvas canvas;
    load(canvas, source);
    source.fill(Qt::black);
    require(sameBytes(canvas.originalImage(), original), "borrowed source must be deep-owned exactly once");
    require(canvas.originalImage().devicePixelRatio() == 1, "source-pixel DPR normalization");
    require(canvas.loadImage(pixels()).code == UIQ::EditorFailure::Code::ImageAlreadyLoaded,
        "another frame cannot silently discard the document");
    canvas.setZoom(.5);
    const QPointF sourcePoint(103, 77);
    require(QLineF(canvas.viewToSource(canvas.sourceToView(sourcePoint)), sourcePoint).length() < .00001,
        "source/view conversion survives fractional zoom and DPR");
    QImage output;
    require(!canvas.renderExport(output) && sameBytes(output, original), "zero-edit export preserves every source byte and alpha");
    std::cout << "PASS source ownership, physical pixel coordinates and lossless zero-edit export\n";
}

void nineToolRendering(const QString& directory)
{
    const auto source = pixels({280, 180});
    for (const auto tool : UIQ::editorTools) {
        UIQ::EditorCanvas canvas; load(canvas, source); canvas.setTool(tool);
        if (tool == UIQ::EditorTool::Number) click(canvas, {70, 80});
        else if (tool == UIQ::EditorTool::Text) {
            click(canvas, {20, 35});
            auto* editor = canvas.findChild<QPlainTextEdit*>(QStringLiteral("shapeTextEditor"));
            require(editor && canvas.textEditing(), "text starts the one shared editor");
            commit(*editor, QStringLiteral("完整文字 Aa\n中文标注"));
            canvas.finishTextEditing();
        } else if (tool == UIQ::EditorTool::Mosaic) {
            // Keep the round brush clear of the control pixel even at 300% DPI.
            drag(canvas, {55, 56}, {170, 125});
        } else drag(canvas, {24, 30}, {170, 125});
        require(canvas.document().activeCount() == 1, "one real shape for every tool");
        QImage output;
        const auto error = canvas.renderExport(output);
        require(!error, "render tool " + UIQ::toolLanguageKey(tool).toStdString() + " status " + std::to_string(static_cast<int>(error.rendering)));
        if (tool != UIQ::EditorTool::Eraser)
            require(!sameBytes(output, source), "real visible pixels for tool " + UIQ::toolLanguageKey(tool).toStdString());
        require(output.pixel(0, 0) == source.pixel(0, 0), "unrelated source pixel remains unchanged");
        save(output, directory, UIQ::toolLanguageKey(tool) + QStringLiteral(".png"));
    }

    UIQ::EditorCanvas canvas; load(canvas, source);
    auto rectangle = canvas.toolStyle(UIQ::EditorTool::Rectangle); rectangle.filled = true;
    canvas.setToolStyle(UIQ::EditorTool::Rectangle, rectangle); canvas.setTool(UIQ::EditorTool::Rectangle);
    drag(canvas, {20, 20}, {220, 150});
    QImage painted; require(!canvas.renderExport(painted), "filled rectangle export");
    require(painted.pixel(70, 70) != source.pixel(70, 70), "filled shape covers test pixel");
    auto eraser = canvas.toolStyle(UIQ::EditorTool::Eraser); eraser.rectangleMode = true;
    canvas.setToolStyle(UIQ::EditorTool::Eraser, eraser); canvas.setTool(UIQ::EditorTool::Eraser);
    drag(canvas, {40, 40}, {120, 110});
    QImage restored; require(!canvas.renderExport(restored), "eraser export");
    require(restored.pixel(70, 70) == source.pixel(70, 70), "eraser restores exact original RGBA inside mask");
    require(restored.pixel(180, 70) == painted.pixel(180, 70), "eraser leaves other edits intact");
    save(restored, directory, QStringLiteral("eraser-restoration.png"));
    std::cout << "PASS all nine real tools, localized full text, mosaic and original-pixel erasing\n";
}

void historyAndCaptureLoss()
{
    UIQ::EditorCanvas canvas; load(canvas, pixels()); canvas.setTool(UIQ::EditorTool::Annotation);
    drag(canvas, {120, 100}, {340, 300});
    // Stay clear of the DPI-scaled upper-left badge even at 300%.
    drag(canvas, {230, 200}, {310, 270});
    require(canvas.document().activeCount() == 2, "transparent annotation interior permits nesting");
    press(canvas, {440, 30}); move(canvas, {570, 110});
    QEvent ungrab(QEvent::UngrabMouse); QApplication::sendEvent(&canvas, &ungrab);
    require(!canvas.pointerGestureActive() && canvas.document().activeCount() == 2,
        "lost capture removes unfinished new annotation");
    drag(canvas, {440, 30}, {570, 110});
    require(canvas.document().findAnnotation(4) && !canvas.document().findAnnotation(3), "cancelled annotation ID is never recycled");
    const auto before = canvas.document().findAnnotation(1)->annotationModel()->bounds();
    press(canvas, {230, 100}); move(canvas, {230, 130});
    QApplication::sendEvent(&canvas, &ungrab);
    const auto after = canvas.document().findAnnotation(1)->annotationModel()->bounds();
    require(after.top > before.top && after.bottom == before.bottom, "existing resize retains its last valid result on lost capture");
    require(canvas.undo() && !canvas.document().findAnnotation(4), "active-prefix undo");
    require(canvas.redo() && canvas.document().findAnnotation(4), "active-prefix redo restores stable ID");
    require(canvas.undo(), "undo before clearing redo branch");
    drag(canvas, {440, 140}, {570, 250});
    require(canvas.document().findAnnotation(5) && !canvas.canRedo(), "redo branch discarded without reusing annotation ID");
    require(canvas.deleteAnnotation(1) && canvas.document().findAnnotation(2), "delete does not renumber surviving notes");
    canvas.setTool(UIQ::EditorTool::Number); click(canvas, {50, 50}); click(canvas, {50, 150});
    auto items = canvas.document().activeItems();
    require(items.back()->ordinaryNumber() == 2, "ordinary numbers are independent of annotation IDs");
    require(canvas.undo(), "undo ordinary number"); click(canvas, {50, 250});
    items = canvas.document().activeItems();
    require(items.back()->ordinaryNumber() == 2, "ordinary number remains active maximum plus one");
    auto preference = canvas.toolStyle(UIQ::EditorTool::Number); preference.value = 42;
    canvas.setToolStyle(UIQ::EditorTool::Number, preference);
    drag(canvas, {50, 250}, {65, 270});
    require(canvas.toolStyle(UIQ::EditorTool::Number).value == 42,
        "moving an old marker does not overwrite the current radius preference");
    std::cout << "PASS nested hit testing, capture cancellation, resize preservation and both ID policies\n";
}

void keyboardDeletesSelectedDrawing()
{
    UIQ::EditorWindow window; load(window, pixels());
    auto* canvas = window.canvas();
    canvas->setTool(UIQ::EditorTool::Rectangle);
    drag(*canvas, {35, 30}, {170, 145});
    const auto* first = canvas->document().activeItems().front().get();
    drag(*canvas, {275, 90}, {420, 220});
    auto* focus = QApplication::focusWidget();
    require(focus == canvas && canvas->document().activeCount() == 2,
        "two rectangles drawn; the canvas owns keyboard input");
    // Merely crossing the first rectangle must not retarget a destructive key.
    sendMouse(*canvas, QEvent::MouseMove, canvas->sourceToView({35, 30}), Qt::NoButton, Qt::NoButton);
    key(*focus, Qt::Key_Delete);
    require(canvas->document().activeCount() == 1 && canvas->document().activeItems().front().get() == first,
        "Delete removes the selected rectangle, not its hovered neighbour");

    QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier, QString(), true);
    QApplication::sendEvent(focus, &repeat);
    require(canvas->document().activeCount() == 1, "holding Delete cannot consume the hovered neighbour");

    click(*canvas, {35, 30});
    QEvent leave(QEvent::Leave); QApplication::sendEvent(canvas, &leave);
    key(*focus, Qt::Key_Backspace);
    require(canvas->document().activeCount() == 0, "Backspace works after the pointer leaves the selected drawing");
    key(*focus, Qt::Key_Delete);
    require(canvas->document().activeCount() == 0, "an empty selection is a no-op");

    canvas->setTool(UIQ::EditorTool::Annotation);
    drag(*canvas, {50, 60}, {160, 150});
    auto* note = window.findChild<QPlainTextEdit*>(QStringLiteral("annotationNoteEditor"));
    require(note && note->hasFocus(), "new annotation focuses its note");
    commit(*note, QStringLiteral("abc"));
    key(*note, Qt::Key_Backspace);
    require(note->toPlainText() == QStringLiteral("ab") && canvas->document().findAnnotation(1),
        "Backspace belongs to text while the note has focus");
    key(*note, Qt::Key_Escape);
    require(canvas->hasFocus(), "Escape returns focus to canvas");
    key(*canvas, Qt::Key_Backspace);
    require(canvas->document().activeCount() == 0, "Backspace deletes the explicit annotation on canvas");
    std::cout << "PASS persistent shape selection, both delete keys and native text ownership\n";
}

void windowDeactivation()
{
    UIQ::EditorWindow window; load(window, pixels());
    auto* canvas = window.canvas(); canvas->setTool(UIQ::EditorTool::Rectangle);
    press(*canvas, {70, 70}); move(*canvas, {180, 160});
    require(canvas->pointerGestureActive(), "real editor window owns an unfinished gesture");
    QEvent deactivate(QEvent::WindowDeactivate); QApplication::sendEvent(&window, &deactivate);
    require(!canvas->pointerGestureActive() && canvas->document().activeCount() == 0,
        "top-level WindowDeactivate ends and discards an unfinished gesture without relying on child FocusOut");
    canvas->setTool(UIQ::EditorTool::Annotation);
    drag(*canvas, {70, 70}, {240, 190});
    const auto before = canvas->document().findAnnotation(1)->annotationModel()->bounds();
    press(*canvas, {150, 70}); move(*canvas, {150, 90});
    const auto moved = canvas->document().findAnnotation(1)->annotationModel()->bounds();
    require(moved.top > before.top && canvas->pointerGestureActive(), "existing editor geometry is actively resizing");
    QApplication::sendEvent(&window, &deactivate);
    const auto kept = canvas->document().findAnnotation(1)->annotationModel()->bounds();
    require(!canvas->pointerGestureActive() && kept.top == moved.top && kept.bottom == moved.bottom,
        "top-level deactivation keeps the existing geometry's last valid result");
    std::cout << "PASS top-level deactivation cancels unfinished drawing and retains existing geometry\n";
}

void textFocusAndToolbar(const QString& directory)
{
    UIQ::EditorWindow window; load(window, pixels({520, 250}));
    require(window.iconFontAvailable(), "embedded legacy icon font loads from the retained static qrc");
    auto* canvas = window.canvas(); canvas->setTool(UIQ::EditorTool::Text);
    click(*canvas, {30, 45});
    auto* editor = window.findChild<QPlainTextEdit*>(QStringLiteral("shapeTextEditor"));
    require(editor, "shared shape editor exists");
    waitUntil([&] { return editor->hasFocus(); }, "actual ordinary text input owns keyboard focus");
    commit(*editor, QStringLiteral("中文输入 Aa"));
    const auto count = canvas->document().activeCount();
    key(*editor, Qt::Key_Return);
    commit(*editor, QStringLiteral("Second line"));
    require(editor->toPlainText().contains(QChar(u'\n')) && canvas->document().activeCount() == count,
        "Enter stays in text input without copying or closing");
    auto* bold = window.findChild<QToolButton*>(QStringLiteral("tool.bold"));
    require(bold && bold->focusPolicy() == Qt::NoFocus, "style controls do not take input focus");
    bold->click(); settle();
    require(canvas->textEditing() && editor->hasFocus() && canvas->toolStyle(UIQ::EditorTool::Text).bold,
        "style changes retain live text editing and native input focus");
    require(editor->font().weight() == QFont::Bold, "ordinary text preserves native Bold rather than annotation SemiBold");
    auto* slider = window.findChild<QSlider*>(QStringLiteral("toolValue"));
    require(slider, "shared style value slider"); slider->setValue(24);
    const auto* shape = canvas->document().activeItems().front().get();
    require(shape->textModel()->style().fontSize == 24 * canvas->devicePixelRatioF(), "font size applies once at source DPI");
    key(*editor, Qt::Key_A, Qt::ControlModifier); key(*editor, Qt::Key_C, Qt::ControlModifier);
    require(QGuiApplication::clipboard()->text() == editor->toPlainText(), "Ctrl+C copies text while text editor owns focus");
    key(*editor, Qt::Key_Escape);
    require(!canvas->textEditing() && window.isVisible(), "Escape finishes text editing without closing the editor window");
    click(*canvas, {45, 57});
    require(canvas->textEditing(), "existing text re-enters the shared input");
    canvas->setFocus(Qt::MouseFocusReason);
    // Exercise real QWidget focus delivery before the subsequent outside press.
    press(*canvas, {440, 200}); release(*canvas, {440, 200});
    require(!canvas->textEditing() && canvas->document().activeCount() == count,
        "one outside click only finishes the prior input after an early FocusOut");
    canvas->setTool(UIQ::EditorTool::Rectangle);
    auto rectangle = canvas->toolStyle(UIQ::EditorTool::Rectangle); rectangle.value = 2;
    canvas->setToolStyle(UIQ::EditorTool::Rectangle, rectangle);
    click(*canvas, {45, 57});
    require(canvas->textEditing() && shape->textModel()->style().fontSize == 24 * canvas->devicePixelRatioF(),
        "re-entering text from another tool cannot replace its font size with a 2px outline");
    auto explicitText = canvas->toolStyle(UIQ::EditorTool::Text); explicitText.value = 30;
    canvas->setToolStyle(UIQ::EditorTool::Text, explicitText);
    require(shape->textModel()->style().fontSize == 30 * canvas->devicePixelRatioF(),
        "explicit Text preferences still apply to the active shared input");
    canvas->finishTextEditing();
    QImage output; require(!canvas->renderExport(output), "complete ordinary text export");
    save(output, directory, QStringLiteral("text-style-input.png"));
    for (const auto tool : UIQ::editorTools) {
        auto* button = window.findChild<QToolButton*>(UIQ::toolLanguageKey(tool));
        require(button && button->width() == 44 && button->height() == 44 && button->iconSize() == QSize(24, 24),
            "shared toolbar preserves 44 DIP targets and 24 DIP icons");
    }
    require(window.findChildren<QPlainTextEdit*>().size() == 2, "one ordinary text input and one full-note input per document");
    std::cout << "PASS native text input, commit events, shortcut ownership and nonactivating 44/24 style controls\n";
}

void notesAndOutput(const QString& directory)
{
    UIQ::EditorWindow window; load(window, pixels({420, 260}));
    auto* canvas = window.canvas(); canvas->setTool(UIQ::EditorTool::Annotation);
    drag(*canvas, {20, 20}, {220, 170});
    auto* note = window.findChild<QPlainTextEdit*>(QStringLiteral("annotationNoteEditor"));
    require(note, "shared full note editor");
    waitUntil([&] { return note->hasFocus(); }, "completed new region focuses the shared note editor after release");
    const QString full = QStringLiteral("完整中文备注，保留全部内容。\nhttps://example.invalid/a/long/path?value=1234567890\n").repeated(60);
    commit(*note, full);
    require(QString::fromStdWString(canvas->document().findAnnotation(1)->annotationModel()->note()) == full,
        "shape owns the complete string, independently of row excerpt");
    const auto count = canvas->document().activeCount();
    key(*note, Qt::Key_A, Qt::ControlModifier); key(*note, Qt::Key_C, Qt::ControlModifier);
    require(QGuiApplication::clipboard()->text() == full && canvas->document().activeCount() == count,
        "note copy shortcut cannot copy/export the whole image");
    key(*note, Qt::Key_Delete);
    require(note->toPlainText().isEmpty() && canvas->document().activeCount() == count,
        "note Delete never deletes the shape");
    key(*note, Qt::Key_Z, Qt::ControlModifier);
    require(note->toPlainText() == full && canvas->document().activeCount() == count,
        "note undo belongs to native text document");
    auto* rectangle = window.findChild<QToolButton*>(QStringLiteral("tool.rect"));
    require(rectangle, "rectangle tool button exists");
    sendMouse(*rectangle, QEvent::MouseButtonPress, rectangle->rect().center(), Qt::LeftButton, Qt::LeftButton);
    sendMouse(*rectangle, QEvent::MouseButtonRelease, rectangle->rect().center(), Qt::LeftButton, Qt::NoButton);
    settle();
    require(canvas->tool() == UIQ::EditorTool::Rectangle && canvas->hasFocus() && !note->hasFocus(),
        "a real drawing-tool click finishes note focus and restores canvas shortcuts");
    require(note->toPlainText() == full &&
        QString::fromStdWString(canvas->document().findAnnotation(1)->annotationModel()->note()) == full,
        "tool changes preserve the complete committed note");
    note->setFocus(); settle();
    auto* fill = window.findChild<QToolButton*>(QStringLiteral("tool.rectFill"));
    require(fill, "rectangle style control exists");
    sendMouse(*fill, QEvent::MouseButtonPress, fill->rect().center(), Qt::LeftButton, Qt::LeftButton);
    sendMouse(*fill, QEvent::MouseButtonRelease, fill->rect().center(), Qt::LeftButton, Qt::NoButton);
    settle();
    require(note->hasFocus() && note->toPlainText() == full,
        "style-only toolbar clicks remain nonactivating while a note is focused");
    QImage complete; require(!canvas->renderExport(complete), "long CJK and URL notes export completely");
    require(complete.width() > canvas->originalImage().width() && complete.height() > canvas->originalImage().height(),
        "full notes expand the output rather than truncate or shrink the source");
    save(complete, directory, QStringLiteral("complete-notes.png"));
    QImage retained(3, 2, QImage::Format_ARGB32); retained.fill(qRgba(9, 33, 77, 111));
    const auto sentinel = retained.copy();
    QtAnnotationRenderer::Options tooSmall; tooSmall.maximumBytes = 4;
    require(static_cast<bool>(canvas->renderExport(retained, tooSmall)) && sameBytes(retained, sentinel),
        "an impossible export budget leaves the earlier output byte-exact");
    require(canvas->document().activeCount() == count && QString::fromStdWString(canvas->document().findAnnotation(1)->annotationModel()->note()) == full,
        "failed full export preserves all edits and complete notes");
    struct Request { quint64 token; UIQ::OutputIntent intent; QImage image; };
    std::vector<Request> requests;
    QObject::connect(&window, &UIQ::EditorWindow::outputRequested, &window,
        [&](quint64 token, UIQ::OutputIntent intent, std::shared_ptr<const UIQ::EditorCanvas::ExportSnapshot> snapshot) {
            // Render and destroy every layout on a worker, with only a value
            // snapshot transferred from the editor.
            auto rendered = std::async(std::launch::async, [snapshot] {
                QImage image;
                require(!UIQ::EditorCanvas::renderSnapshot(*snapshot, image), "worker renders the immutable editor snapshot");
                return image;
            }).get();
            requests.push_back({token, intent, std::move(rendered)});
        });
    require(!window.requestOutput(UIQ::OutputIntent::Clipboard) && requests.empty(), "unwired output never pretends success");
    window.setOutputEnabled(UIQ::OutputIntent::Clipboard, true);
    window.setOutputEnabled(UIQ::OutputIntent::SaveAs, true);
    window.setOutputEnabled(UIQ::OutputIntent::Archive, true);
    window.setOutputEnabled(UIQ::OutputIntent::Pin, true);
    require(window.requestOutput(UIQ::OutputIntent::Clipboard) && window.outputPending(), "owned async output request");
    require(!canvas->interactionEnabled() && canvas->cursor().shape() != Qt::BusyCursor &&
        sameBytes(requests.back().image, complete), "pending output uses the identical worker-rendered snapshot without a busy cursor");
    require(!window.requestOutput(UIQ::OutputIntent::Clipboard) && requests.size() == 1, "pending snapshot rejects duplicate output");
    const auto first = requests.back().token;
    window.completeOutput(first + 100, UIQ::OutputResult::Succeeded);
    require(window.outputPending(), "unrelated completion token is ignored");
    window.completeOutput(first, UIQ::OutputResult::Failed, QStringLiteral("Disk full"));
    require(!window.outputPending() && window.isVisible() && canvas->interactionEnabled(), "failure returns the intact editor to use");
    require(window.findChild<QLabel*>(QStringLiteral("editorStatus"))->text() == QStringLiteral("Disk full"), "host failure is visible");
    window.completeOutput(first, UIQ::OutputResult::Succeeded);
    require(window.isVisible(), "late success for a failed operation cannot close the document");
    note->setFocus(); key(*note, Qt::Key_S, Qt::ControlModifier);
    require(window.outputPending() && requests.back().intent == UIQ::OutputIntent::SaveAs,
        "explicit Ctrl+S remains available while writing a note");
    window.completeOutput(requests.back().token, UIQ::OutputResult::Cancelled);
    require(window.isVisible() && !window.outputPending(), "cancelled save retains the window and all text");
    window.setCloseOnSuccessfulOutput(false);
    require(window.requestOutput(UIQ::OutputIntent::Pin), "real pin intent reaches the host");
    window.completeOutput(requests.back().token, UIQ::OutputResult::Succeeded);
    require(window.isVisible(), "host can keep a pinned editor open after successful output");
    if (!directory.isEmpty()) require(window.grab().save(QDir(directory).filePath(QStringLiteral("editor-window.png"))), "real QWidget PNG capture");
    window.setCloseOnSuccessfulOutput(true);
    require(window.requestOutput(UIQ::OutputIntent::Archive), "completion/archive intent reaches host");
    window.completeOutput(requests.back().token, UIQ::OutputResult::Succeeded);
    require(!window.isVisible(), "capture completion closes only after host-confirmed success");
    std::cout << "PASS full notes, keyboard isolation, all-or-nothing rendering and asynchronous success/failure/cancel tokens\n";
}

void imageFrame()
{
    QImage source(140, 120, QImage::Format_ARGB32);
    source.fill(Qt::white);
    UIQ::EditorWindow window;
    load(window, source);
    auto* canvas = window.canvas();
    const auto verifyFrame = [&] {
        const auto frame = window.grab().toImage();
        const auto dpr = frame.devicePixelRatio();
        // Qt rounds the two edges of each filled logical rectangle. At
        // fractional DPR a rounded width or offset need not land on that edge.
        const auto outline = [&](int margin) {
            const auto from = canvas->mapTo(&window, QPoint(-margin, -margin));
            const auto to = canvas->mapTo(&window, QPoint(canvas->width() + margin, canvas->height() + margin));
            return QRect((QPointF(from) * dpr).toPoint(), (QPointF(to) * dpr).toPoint() - QPoint(1, 1));
        };
        const auto image = outline(0), inner = outline(1), outer = outline(2);
        require(frame.rect().contains(outer), "The complete frame fits outside the visible image");
        const int x = image.center().x(), y = image.center().y();
        const std::array sides{
            std::pair{QPoint(outer.left(), y), QPoint(inner.left(), y)},
            std::pair{QPoint(outer.right(), y), QPoint(inner.right(), y)},
            std::pair{QPoint(x, outer.top()), QPoint(x, inner.top())},
            std::pair{QPoint(x, outer.bottom()), QPoint(x, inner.bottom())}};
        for (const auto& [dark, light] : sides)
            require(qGray(frame.pixel(light)) - qGray(frame.pixel(dark)) > 128,
                "The image has adjacent dark and light strokes on each side");
        for (const auto point : {image.topLeft(), image.topRight(), image.bottomLeft(), image.bottomRight()})
            require(frame.pixelColor(point) == Qt::white, "Display chrome does not cover the image corners");
    };
    verifyFrame();
    sendMouse(*canvas, QEvent::MouseButtonPress, {25, 25}, Qt::RightButton, Qt::RightButton);
    settle();
    verifyFrame();
    QImage exported;
    require(!canvas->renderExport(exported) && sameBytes(exported, source),
        "The editor frame is absent from exported pixels");
}

void zoomAndPureImage()
{
    UIQ::EditorWindow window; load(window, pixels({1200, 900}));
    auto* canvas = window.canvas(); canvas->setTool(UIQ::EditorTool::Rectangle);
    auto* scroll = window.findChild<QScrollArea*>(QStringLiteral("editorScrollArea"));
    require(scroll, "source canvas scrolling view");
    canvas->setZoom(1); settle();
    scroll->horizontalScrollBar()->setValue(100); scroll->verticalScrollBar()->setValue(80);
    const QPointF anchor(250, 200);
    const auto oldValue = QPointF(scroll->horizontalScrollBar()->value(), scroll->verticalScrollBar()->value());
    const auto physicalPoint = canvas->viewToSource(anchor);
    canvas->setZoom(1.1, anchor); settle();
    const QPointF viewportAfter = canvas->sourceToView(physicalPoint) - QPointF(scroll->horizontalScrollBar()->value(), scroll->verticalScrollBar()->value());
    require(QLineF(viewportAfter, anchor - oldValue).length() <= 2, "zoom preserves the pointer's source-pixel anchor with existing scroll offsets");
    sendMouse(*canvas, QEvent::MouseButtonPress, {25, 25}, Qt::RightButton, Qt::RightButton); settle();
    require(canvas->pureImageMode() && canvas->tool() == UIQ::EditorTool::None,
        "right click enters pure-image mode and clears the drawing tool");
    sendMouse(*canvas, QEvent::MouseButtonPress, {25, 25}, Qt::RightButton, Qt::RightButton); settle();
    require(!canvas->pureImageMode(), "right click restores editing chrome");
    std::cout << "PASS pointer-anchored zoom and shared pure-image interaction\n";
}

void hoverUpdates()
{
    struct Watch final : QObject {
        bool requested{}, painted{};
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::UpdateRequest) requested = true;
            if (event->type() == QEvent::Paint) painted = true;
            return false;
        }
    } watch;
    QImage source(360, 240, QImage::Format_RGB32); source.fill(Qt::white);
    UIQ::EditorCanvas canvas; load(canvas, source);
    canvas.setTool(UIQ::EditorTool::Rectangle);
    drag(canvas, {50, 50}, {150, 125});
    drag(canvas, {200, 40}, {300, 155});
    canvas.installEventFilter(&watch);
    const auto hover = [&](QPointF point) {
        watch.requested = watch.painted = false;
        sendMouse(canvas, QEvent::MouseMove, canvas.sourceToView(point), Qt::NoButton, Qt::NoButton);
        // Flush only this top-level widget's posted request. Native exposure
        // and cursor motion should not determine whether a move asked to paint.
        QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    };
    hover({20, 12});
    hover({22, 12});
    require(!watch.requested && !watch.painted && canvas.cursor().shape() == Qt::CrossCursor,
        "moving through empty space should not repaint the document");
    hover({50, 50});
    require(watch.painted && canvas.cursor().shape() == Qt::SizeFDiagCursor, "enter first box");
    hover({51, 51});
    require(!watch.requested && !watch.painted, "same handle has no visual change");
    canvas.setInteractionEnabled(false);
    canvas.setInteractionEnabled(true);
    hover({51, 51});
    require(!watch.requested && !watch.painted, "a brief output did not hide the hover handles");
    canvas.setInteractionEnabled(false);
    canvas.repaint(); // A newly exposed output window hides handles while busy.
    canvas.setInteractionEnabled(true);
    hover({51, 51});
    require(watch.painted, "a move on the same handle after output must restore hidden handles");
    hover({150, 50});
    require(canvas.cursor().shape() == Qt::SizeBDiagCursor, "different handle still updates cursor");
    hover({200, 40});
    require(watch.painted, "changing the hovered shape updates both sets of handles");
    hover({22, 12});
    require(watch.painted, "leaving a shape removes its handles");
    canvas.update();
    hover({21, 11});
    require(watch.painted, "an idle move cannot cancel an outstanding repaint");

    canvas.setTool(UIQ::EditorTool::Number);
    click(canvas, {40, 185});
    hover({40, 185});
    wheel(canvas, {40, 185});
    hover({40, 185});
    require(watch.painted, "same-target motion must clear the number wheel preview");
    hover({40, 185});
    require(!watch.requested && !watch.painted, "number handles are already visible");
    require(canvas.undo() && canvas.redo(), "history survives hover and wheel");
    std::cout << "PASS idle hover, cursor, wheel preview and pending repaints\n";
}

struct PaintRegions final : QObject {
    QRegion damage;
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) damage += static_cast<QPaintEvent*>(event)->region();
        return false;
    }
};

QImage replayPreview(UIQ::EditorCanvas& canvas, QImage previous, const QRegion& area)
{
    QPainter painter(&previous);
    canvas.render(&painter, area.boundingRect().topLeft(), area);
    require(painter.end(), "Finish replaying the requested paint region");
    return previous;
}

void partialPreviews()
{
    using Tool = UIQ::EditorTool;
    PaintRegions watch;
    UIQ::EditorCanvas canvas;
    load(canvas, pixels({400, 320}));
    canvas.installEventFilter(&watch);

    const auto check = [&](const char* operation, auto action, bool partial = true) {
        // A pre-existing full refresh (for example on creation) is legitimate.
        // Finish it before observing the region requested by this action.
        QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
        const QImage before = canvas.grab().toImage();
        watch.damage = {};
        action();
        QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
        const auto area = watch.damage;
        const QImage after = canvas.grab().toImage();
        require(!sameBytes(before, after), std::string("No visible change in ") + operation);
        const auto dpr = canvas.devicePixelRatioF();
        const bool fractional = dpr != qRound(dpr);
        const bool expectLocal = partial && (!fractional || canvas.zoom() == 1. || canvas.zoom() == 2.);
        require(!area.isEmpty() && (area != QRegion(canvas.rect())) == expectLocal,
            std::string("Unexpected paint region in ") + operation);
        require(sameBytes(replayPreview(canvas, before, area), after),
            std::string("Partial paint differs from full preview in ") + operation);
        require(!sameBytes(replayPreview(canvas, before, QRect(0, 0, 1, 1)), after),
            "Missing pixels must fail the comparison");
        return area;
    };
    const auto hover = [&](QPointF source) {
        sendMouse(canvas, QEvent::MouseMove, canvas.sourceToView(source), Qt::NoButton, Qt::NoButton);
    };
    const auto undo = [&] { require(canvas.undo(), "Undo active layer"); };
    const auto redo = [&] { require(canvas.redo(), "Redo inactive layer"); };

    canvas.setTool(Tool::Rectangle);
    canvas.setToolStyle(Tool::Rectangle, {.value = 8.f});
    drag(canvas, {22, 24}, {214, 172});
    canvas.setTool(Tool::Mosaic);
    drag(canvas, {1, 1}, {160, 92});
    require(canvas.document().activeCount() == 2, "Add mosaic away from the scaled outline");
    canvas.setTool(Tool::Eraser);
    drag(canvas, {250, 160}, {140, 85});
    require(canvas.document().activeCount() == 3, "Add eraser away from the scaled outline");
    canvas.setTool(Tool::Ellipse);
    canvas.setToolStyle(Tool::Ellipse, {.value = 7.f, .filled = true});
    // Keep the press well below the diagonal mosaic stroke. Its hit band
    // changes with DPI, even when the original image size is unchanged.
    constexpr QPointF ellipseCorner{59, 109};
    drag(canvas, ellipseCorner, {261, 244});
    require(canvas.document().activeCount() == 4, "Add ellipse away from the scaled outline");
    canvas.setTool(Tool::Rectangle);
    drag(canvas, {350, 285}, {88, 74});
    require(canvas.document().activeCount() == 5, "Set up overlapping box and effect layers");
    QImage original;
    require(!canvas.renderExport(original), "Full overlapping export");

    for (const auto zoom : {.65, 1., 1.375, 2.}) {
        // This is a hover-only paint check; the preceding drawing was selected
        // explicitly and keeps its own handles when the pointer moves away.
        canvas.setTool(Tool::None);
        canvas.setTool(Tool::Rectangle);
        canvas.setZoom(zoom);
        hover({370, 12});
        settle();
        check("enter rectangle", [&] { hover({350, 285}); });
        check("start resize", [&] { press(canvas, {350, 285}); });
        check("resize across other layers", [&] { move(canvas, {175, 100}); });
        check("restore size", [&] { move(canvas, {350, 285}); });
        check("finish resize", [&] {
            sendMouse(canvas, QEvent::MouseButtonRelease, canvas.sourceToView({350, 285}), Qt::LeftButton, Qt::NoButton);
        });
        const auto hoverArea = check("change to ellipse", [&] { hover(ellipseCorner); });
        if (hoverArea != QRegion(canvas.rect()))
            require(!hoverArea.contains(canvas.sourceToView({160, 176}).toPoint()),
                "hovering a filled ellipse cannot change its center pixels");
        check("clear handles", [&] { hover({370, 12}); });
        check("undo outline", undo);
        check("undo filled ellipse", undo);
        check("redo filled ellipse", redo);
        check("redo outline", redo);
        QImage restored;
        require(!canvas.renderExport(restored) && sameBytes(restored, original), "Zoom and preview never change export");
    }
    check("undo outline", undo);
    check("undo ellipse", undo);
    check("undo eraser", undo, false);
    check("undo mosaic", undo, false);
    drag(canvas, {301, 275}, {445, 370});
    require(!canvas.canRedo(), "New clipped box clears the redo branch");
    check("undo clipped box", undo);
    check("redo clipped box", redo);
    std::cout << "PASS partial paint, zoom, clipping, effect fallback, history and full pixel comparisons\n";
}

void overlappingPreviews()
{
    UIQ::EditorCanvas canvas;
    load(canvas, pixels({480, 360}));
    canvas.setTool(UIQ::EditorTool::Rectangle);
    for (int i = 79; i >= 0; --i) {
        const QPointF start(20 + 30 * (i % 10), 20 + 30 * (i / 10));
        press(canvas, start);
        move(canvas, {410, 310});
        sendMouse(canvas, QEvent::MouseButtonRelease, canvas.sourceToView({410, 310}), Qt::LeftButton, Qt::NoButton);
    }
    require(canvas.document().activeCount() == 80, "Create overlapping outlines with a common corner");
    drag(canvas, {424, 20}, {469, 67});
    canvas.setTool(UIQ::EditorTool::None);
    settle();
    PaintRegions watch;
    canvas.installEventFilter(&watch);
    require(canvas.undo(), "Undo an isolated outline");
    QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    require(!watch.damage.isEmpty() && watch.damage != QRegion(canvas.rect()),
        "An isolated outline still repaints locally in a large document");
    const auto before = canvas.grab().toImage();
    watch.damage = {};
    require(canvas.undo(), "Undo a dense outline");
    QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    require(watch.damage == QRegion(canvas.rect()), "Avoid fragmented clipping across overlapping outlines");
    require(!sameBytes(before, canvas.grab().toImage()), "Undo changes the visible outline");
    require(canvas.redo() && sameBytes(before, canvas.grab().toImage()), "Redo restores the overlapping outlines");
}

void scaledPreviews()
{
    // Starting a clipped, scaled image at another pixel can change nearest
    // neighbour rounding. Undo an outline over a different color in every
    // source column and reconstruct the displayed result from the dirty area.
    const auto trial = [&](const QImage& source, qreal zoom, QPointF from, QPointF to) {
        UIQ::EditorCanvas canvas;
        load(canvas, source);
        canvas.setZoom(zoom);
        canvas.setTool(UIQ::EditorTool::Rectangle);
        drag(canvas, from, to);
        QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
        auto shown = canvas.grab().toImage();
        PaintRegions watch;
        canvas.installEventFilter(&watch);
        require(canvas.undo(), "Undo scaled outline");
        QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
        const auto area = watch.damage;
        require(!area.isEmpty(), "Missing scaled update");
        const auto replayed = replayPreview(canvas, std::move(shown), area);
        require(sameBytes(replayed, canvas.grab().toImage()), "Scaled damage changed source pixel selection");
        require(area == QRegion(canvas.rect()), "Unsafe scaled sampling requires full repaint");
    };
    trial(pixels({211, 145}), 7.9, {174, 65}, {181, 76});
    trial(pixels({620, 140}), .965, {430, 65}, {484, 85});
    trial(pixels({211, 145}).convertToFormat(QImage::Format_ARGB32_Premultiplied), .975, {20, 20}, {180, 110});
    // Exact binary reductions can still place each sample on an integer
    // boundary. Fast RGB scaling and clipped rasterizing then round differently.
    trial(pixels({211, 145}).convertToFormat(QImage::Format_RGB32), .125, {40, 24}, {155, 87});
}

void selectionChromeAndWheel()
{
    QImage source(300, 220, QImage::Format_RGB32); source.fill(Qt::white);
    UIQ::EditorCanvas canvas; load(canvas, source); canvas.setTool(UIQ::EditorTool::Annotation);
    drag(canvas, {70, 50}, {210, 160});
    QEvent leave(QEvent::Leave); QApplication::sendEvent(&canvas, &leave);
    canvas.setAnnotationPanelVisible(false);
    const auto unselected = canvas.grab().toImage();
    canvas.setAnnotationPanelVisible(true);
    const auto selected = canvas.grab().toImage();
    require(!sameBytes(selected, unselected), "selected annotation keeps real handles after the pointer enters the note panel");
    QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    PaintRegions output;
    canvas.installEventFilter(&output);
    canvas.setInteractionEnabled(false);
    canvas.setInteractionEnabled(true);
    QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    require(output.damage.isEmpty(), "a brief output must not redraw an untouched selection");
    canvas.setInteractionEnabled(false);
    const auto busy = canvas.grab().toImage();
    require(sameBytes(busy, unselected), "exposure during output omits selection handles");
    output.damage = {};
    canvas.setInteractionEnabled(true);
    QCoreApplication::sendPostedEvents(&canvas, QEvent::UpdateRequest);
    const auto restored = output.damage;
    canvas.removeEventFilter(&output);
    require(!restored.isEmpty() && sameBytes(replayPreview(canvas, busy, restored), selected),
        "selection handles return after exposure without a mouse move");
    press(canvas, {140, 50});
    require(canvas.pointerGestureActive(), "existing annotation begins a captured resize");
    require(sameBytes(canvas.grab().toImage(), unselected), "hover handles stay out of the active gesture paint");
    QEvent ungrab(QEvent::UngrabMouse); QApplication::sendEvent(&canvas, &ungrab);

    canvas.setTool(UIQ::EditorTool::Number); click(canvas, {40, 100});
    const auto* marker = canvas.document().activeItems().back().get();
    const auto& model = std::get<Editor::NumberModel>(marker->geometry());
    const auto middle = model.outline().middle;
    const QPointF handle(middle.x, middle.y);
    const auto radius = model.radius();
    sendMouse(canvas, QEvent::MouseMove, canvas.sourceToView(handle), Qt::NoButton, Qt::NoButton);
    for (int i = 0; i < 6; ++i) {
        wheel(canvas, handle);
        // Fractional DPI round-trips each pixel step through a logical float.
        require(qFuzzyCompare(model.radius(), radius + float(i + 1)),
            "continuous wheel resizing retains its moving handle target until pointer motion");
    }
    const auto wheelPreview = canvas.grab().toImage();
    sendMouse(canvas, QEvent::MouseMove, canvas.sourceToView({40, 100}), Qt::NoButton, Qt::NoButton);
    require(!sameBytes(canvas.grab().toImage(), wheelPreview), "number handles return on pointer motion after wheel adjustment");

    UIQ::EditorWindow window; load(window, source); window.canvas()->setTool(UIQ::EditorTool::Annotation);
    drag(*window.canvas(), {70, 50}, {210, 160});
    auto* collapse = window.findChild<QToolButton*>(QStringLiteral("annotationCollapse"));
    auto* panel = window.findChild<QWidget*>(QStringLiteral("annotationPanel"));
    require(collapse && panel && !panel->isHidden(), "shared annotation rail is open");
    collapse->click(); settle();
    require(panel->isHidden() && window.canvas()->tool() == UIQ::EditorTool::None &&
        window.canvas()->document().activeCount() == 1, "collapse returns to pin movement without removing any annotation");
    std::cout << "PASS selected-region chrome, capture paint, continuous number wheel and annotation collapse\n";
}

void inlineNoteLayout(const QString& directory)
{
    UIQ::EditorWindow window; window.setTranslator(text);
    require(!window.loadImage(pixels({530, 540})), "inline note source image");
    show(window);
    auto* canvas = window.canvas();
    canvas->setTool(UIQ::EditorTool::Annotation);
    auto* panel = window.findChild<QWidget*>(QStringLiteral("annotationPanel"));
    auto* list = panel->findChild<QListView*>(QStringLiteral("annotationList"));
    auto* input = panel->findChild<QPlainTextEdit*>(QStringLiteral("annotationNoteEditor"));
    auto* remove = panel->findChild<QToolButton*>(QStringLiteral("annotationDelete"));
    const auto sameEditor = [&] {
        return panel->findChildren<QPlainTextEdit*>().size() == 1 && input->parentWidget() == list->viewport();
    };
    const auto checkInline = [&] {
        const auto row = list->visualRect(list->currentIndex());
        require(row.contains(input->geometry()) && input->hasFocus() && sameEditor(),
            "The single shared input sits inside the current card and has focus");
    };
    const auto clickRow = [&](int row) {
        const auto index = list->model()->index(row, 0);
        list->scrollTo(index, QAbstractItemView::EnsureVisible);
        settle();
        const QPoint position = list->visualRect(index).center();
        sendMouse(*list->viewport(), QEvent::MouseButtonPress, position, Qt::LeftButton, Qt::LeftButton);
        sendMouse(*list->viewport(), QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton);
        settle();
        checkInline();
    };
    const auto first = QStringLiteral("第一行说明\n第二行在卡片中换行\nThird line is still visible");
    const auto second = QStringLiteral("第二条笔记\n补充第二条");
    drag(*canvas, {30, 34}, {180, 110}); checkInline();
    commit(*input, first);
    const auto oldViewport = canvas->mapTo(&window, QPoint());
    press(*canvas, {35, 166});
    require(canvas->pointerGestureActive() && !input->hasFocus() &&
        list->model()->rowCount() == 1 && canvas->mapTo(&window, QPoint()) == oldViewport,
        "A captured drag leaves the panel and viewport in place without taking note focus");
    move(*canvas, {160, 250}); release(*canvas, {160, 250});
    checkInline();
    commit(*input, second);
    drag(*canvas, {215, 100}, {400, 340}); checkInline();
    commit(*input, QStringLiteral("第三条\n保存原图与完整说明"));
    require(list->geometry().bottom() >= panel->rect().bottom() - 6 &&
        !panel->findChild<QWidget*>(QStringLiteral("annotationHeading")), "The list extends to the panel bottom");
    require(list->model()->index(0, 0).data().toString().contains(QChar(QChar::LineSeparator)),
        "Inactive card previews retain authored line breaks");
    require(remove->geometry().bottom() < list->geometry().top() && remove->isEnabled(),
        "Delete applies to the selected note and remains visible above the scrollable list");
    if (!directory.isEmpty()) require(window.grab().save(QDir(directory).filePath(QStringLiteral("annotation-inline.png"))),
        "inline notes PNG evidence");

    clickRow(0);
    require(input->toPlainText() == first && canvas->document().selectedAnnotation() == 1,
        "Clicking an inactive card edits its own complete note");
    commit(*input, QStringLiteral("\n支持中文和长文本。").repeated(100));
    const auto longText = input->toPlainText();
    require(input->verticalScrollBar()->maximum() > 0, "Long notes scroll inside the active card");
    clickRow(1);
    require(input->toPlainText() == second, "Switching cards loads the other note");
    clickRow(0);
    require(input->toPlainText() == longText, "Switching back retains the complete long note");
    key(*input, Qt::Key_Escape);
    require(canvas->hasFocus(), "Escape returns to image shortcuts");
    click(*canvas, {110, 34}); checkInline();
    require(input->toPlainText() == longText, "Clicking the region's edge returns to the same inline note");
    remove->click(); settle();
    require(!canvas->document().findAnnotation(1) && canvas->document().findAnnotation(2),
        "Header Delete removes only the active annotation");
    require(canvas->undo() && canvas->redo() && canvas->document().findAnnotation(3),
        "Image history retains the added shape's ID after the inline edit");
    std::cout << "PASS inline note layout, multiline previews, single input, drag deferral, long text and active deletion\n";
}

}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    const QString directory = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    try {
        if (!directory.isEmpty()) require(QDir().mkpath(directory), "create image evidence directory");
        const QFontInfo info(app.font());
        std::cout << "FONT " << info.family().toStdString() << " / " << info.pixelSize() << " px; QPA "
                  << QGuiApplication::platformName().toStdString() << '\n';
        sourceOwnershipAndScale(); nineToolRendering(directory); historyAndCaptureLoss(); keyboardDeletesSelectedDrawing(); windowDeactivation();
        textFocusAndToolbar(directory); notesAndOutput(directory); imageFrame(); zoomAndPureImage();
        hoverUpdates(); partialPreviews(); overlappingPreviews(); scaledPreviews(); selectionChromeAndWheel(); inlineNoteLayout(directory);
        std::cout << "PASS real Qt editor component contracts (physical multi-monitor/IME sessions remain separate acceptance)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
