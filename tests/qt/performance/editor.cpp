#include "probe.h"
#include "ui/qt/EditorWindow.h"

#include <QInputMethodEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScreen>
#include <QWindow>

namespace HuhuCapture::Tests::Performance {
namespace {
namespace ui = UI::Qt;
using Tool = ui::EditorTool;

struct Paints final : QObject {
    int paints{}, moves{};
    qint64 pixels{};
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            ++paints;
            const auto& region = static_cast<QPaintEvent*>(event)->region();
            for (const auto& rect : region) pixels += qint64(rect.width()) * rect.height();
        }
        if (event->type() == QEvent::MouseMove) ++moves;
        return false;
    }
};

void mouse(ui::EditorCanvas& canvas, QEvent::Type type, QPointF source, bool held)
{
    const auto point = canvas.sourceToView(source);
    QMouseEvent event(type, point, canvas.mapToGlobal(point),
        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, held ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &event);
}

void drag(ui::EditorCanvas& canvas, QPointF from, QPointF to)
{
    mouse(canvas, QEvent::MouseButtonPress, from, true);
    if (from != to) mouse(canvas, QEvent::MouseMove, to, true);
    mouse(canvas, QEvent::MouseButtonRelease, to, false);
}

void commit(QPlainTextEdit* editor, const QString& text)
{
    require(editor, "Missing input field");
    QInputMethodEvent input;
    input.setCommitString(text);
    QApplication::sendEvent(editor, &input);
}

// One full event-loop and window-system round trip even when no paint is due.
// This measures the Qt desktop path, not a physical monitor's scan-out.
void present()
{
    events();
    QGuiApplication::sync();
}

void history(ui::EditorCanvas& canvas, Sample& sample, int count)
{
    const auto active = canvas.document().activeCount();
    for (const auto redo : {false, true}) {
        const auto step = redo ? QStringLiteral("redo") : QStringLiteral("undo");
        for (int i = 0; i < count; ++i) {
            const auto start = now();
            require(redo ? canvas.redo() : canvas.undo(), "Incomplete history operation");
            present();
            sample.add(step, start, now());
        }
        require(canvas.document().activeCount() == (redo ? active : active - count), "Wrong active prefix");
    }
}

void dense(ui::EditorCanvas& canvas, Sample& sample, int count, bool overlap)
{
    canvas.setTool(Tool::Rectangle);
    const auto start = now();
    QPointF anchor;
    // Bottom-right first so a press never hits the border of a prior box.
    for (int i = count - 1; i >= 3; --i) {
        anchor = {30. + (i % 40) * (overlap ? 39 : 94), 30. + (i / 40) * (overlap ? 35 : 82)};
        drag(canvas, anchor, overlap ? QPointF(3270, 1790) : anchor + QPointF(53, 39));
    }
    canvas.setTool(Tool::Mosaic);
    drag(canvas, {20, 15}, {65, 50});
    canvas.setTool(Tool::Eraser);
    drag(canvas, {89, 15}, {114, 49});
    canvas.setTool(Tool::Text);
    drag(canvas, {1700, 2040}, {1700, 2040});
    commit(canvas.findChild<QPlainTextEdit*>("shapeTextEditor"), QStringLiteral("Text 中文"));
    canvas.finishTextEditing();
    canvas.setTool(Tool::Rectangle);
    present();
    require(canvas.document().activeCount() == size_t(count), "Unable to prepare exact shape count");
    sample.metrics["setup_ns"] = now() - start;
    sample.metrics["shapes"] = count;
    Paints observer;
    canvas.installEventFilter(&observer);
    const auto hover = now();
    qint64 slowest{};
    // Four background positions followed by a visible handle. Keep all
    // 120 dispatches and synchronization points even when no paint is needed.
    for (int group = 0; group < 24; ++group) {
        const auto before = now();
        for (int step = 0; step < 5; ++step) {
            const auto startStep = now();
            mouse(canvas, QEvent::MouseMove, step == 4 ? anchor : QPointF(13 + 5 * group + step, 2130), false);
            require((canvas.cursor().shape() == Qt::CrossCursor) == (step != 4), "Incorrect hover cursor");
            present();
            slowest = std::max(slowest, now() - startStep);
        }
        sample.add("hover", before, now());
    }
    sample.metrics["hover_ns"] = now() - hover;
    sample.metrics["hover_max_step_ns"] = slowest;
    sample.metrics["hover_paints"] = observer.paints;
    sample.metrics["hover_moves"] = observer.moves;
    sample.metrics["hover_pixels"] = observer.pixels;
    require(observer.moves >= 120, "Lost pointer input");
    const auto box = [&] {
        const auto active = canvas.document().activeItems();
        require(active.size() == size_t(count), "A drag changed the active shape count");
        return std::get<Editor::BoxModel>(active[count - 4]->geometry()).bounds();
    };
    const auto original = box();
    require(original.left == anchor.x() && original.top == anchor.y(), "Wrong target rectangle");
    for (int i = 0; i < 20; ++i) {
        const auto other = anchor + QPointF(4, 3);
        const auto before = now();
        drag(canvas, i % 2 ? other : anchor, i % 2 ? anchor : other);
        present();
        sample.add("drag", before, now());
        const auto after = box();
        const auto expected = i % 2 ? anchor : other;
        require(after.left == expected.x() && after.top == expected.y() && after.right == original.right &&
            after.bottom == original.bottom, "Drag did not resize the intended corner");
    }
    history(canvas, sample, std::min(count, 100));
    sample.metrics["paints"] = observer.paints;
    sample.metrics["paint_pixels"] = observer.pixels;
}

void notes(ui::EditorWindow& window, Sample& sample, int count)
{
    auto& canvas = *window.canvas();
    canvas.setTool(Tool::Annotation);
    auto* input = window.findChild<QPlainTextEdit*>("annotationNoteEditor");
    require(input, "Missing shared editor");
    QPointF from;
    for (int i = 0; i < count; ++i) {
        from = i == 0 ? QPointF(20, 20) : i == 1 ? QPointF(72, 72) :
            QPointF(32 + 180 * ((i - 2) % 10), 260 + 156 * ((i - 2) / 10));
        const auto size = i == 0 ? QPointF(330, 179) : QPointF(107, 73);
        const auto start = now();
        drag(canvas, from, from + size);
        waitFor([&] { return input->hasFocus(); }, "Note input never received focus");
        present();
        sample.add("region", start, now());
        const auto* shape = canvas.document().findAnnotation(i + 1);
        require(shape && canvas.document().selectedAnnotation() == quint64(i + 1), "Incorrect note identity");
        if (i % 3 == 1) continue;
        const auto text = QStringLiteral("完整中文备注 %1 https://example.invalid/long/12345\n").arg(i + 1)
            .repeated(i % 5 ? 1 : 6);
        const auto typing = now();
        commit(input, text);
        present();
        sample.add("note", typing, now());
        require(QString::fromStdWString(shape->annotationModel()->note()) == text, "Incomplete note");
    }
    const auto* last = canvas.document().findAnnotation(count)->annotationModel();
    const auto original = last->bounds();
    const auto edge = from + QPointF(32, 0);
    const auto move = now();
    drag(canvas, edge, edge + QPointF(5, 4));
    present();
    sample.add("drag", move, now());
    require(canvas.document().activeCount() == size_t(count) && last->bounds().left == original.left + 5 &&
        last->bounds().right == original.right + 5 && last->bounds().top == original.top + 4 &&
        last->bounds().bottom == original.bottom + 4, "Note move did not translate the region");
    // Finishing an existing drag intentionally leaves the focus on the
    // canvas. Click its translated border before sending another IME commit.
    const auto click = now();
    drag(canvas, edge + QPointF(5, 4), edge + QPointF(5, 4));
    waitFor([&] { return input->hasFocus(); }, "Existing note did not receive focus");
    present();
    sample.add("select-note", click, now());
    const auto suffix = QStringLiteral("末项");
    const auto expected = input->toPlainText() + suffix;
    input->moveCursor(QTextCursor::End);
    const auto before = now();
    commit(input, suffix);
    present();
    sample.add("note", before, now());
    require(last->note() == expected.toStdWString(), "Last note update missing");
    history(canvas, sample, 1);
    require(canvas.document().findAnnotation(count)->annotationModel()->note() == expected.toStdWString(),
        "Redo lost the last note");
    sample.metrics["notes"] = count;
}
} // namespace

void edit(Sample& sample, const QString& scenario)
{
    const bool copy = scenario.startsWith("notes-");
    Workspace workspace;
    QImage image(copy ? QSize(1920, 1080) : QSize(3840, 2160), QImage::Format_ARGB32);
    image.fill(QColor(245, 248, 250));
    {
        QPainter painter(&image);
        for (int i = 0; i < image.width(); i += 41)
            painter.fillRect(i, 0, 9, image.height(), QColor(225, 225, 227));
    }
    QPointer<ui::EditorWindow> window = workspace.media.openEditor(image, true, QGuiApplication::primaryScreen());
    require(window, "Editor did not open");
    waitFor([&] { return window->windowHandle() && window->windowHandle()->isExposed(); }, "Editor not exposed");
    present();
    auto& canvas = *window->canvas();
    if (copy) {
        const int count = scenario.mid(6).toInt();
        require(count == 1 || count == 10 || count == 50, "Invalid note count");
        notes(*window, sample, count);
    } else {
        require(scenario == "editor-small" || scenario == "editor-sparse" || scenario == "editor-overlap",
            "Unknown editor workload");
        dense(canvas, sample, scenario == "editor-small" ? 10 : 1000, scenario == "editor-overlap");
    }
    const auto path = workspace.files.filePath("editor.png");
    std::unique_ptr<Receiver> reader;
    if (copy) reader = std::make_unique<Receiver>();
    int receipts{};
    ui::OutputResult status = ui::OutputResult::Failed;
    QObject listener;
    QObject::connect(window, &ui::EditorWindow::outputFinished, &listener,
        [&](auto, auto value) { ++receipts; status = value; });
    const auto started = now();
    require(window->requestOutput(copy ? ui::OutputIntent::Clipboard : ui::OutputIntent::SaveAs), "Output rejected");
    if (!copy) saveAs(window, path);
    waitFor([&] { return receipts && !workspace.media.busy(); }, "Editor output incomplete");
    const auto finished = now();
    require(status == ui::OutputResult::Succeeded && receipts == 1, "Editor export failed");
    const auto receipt = reader ? reader->result(started) : QJsonObject{};
    sample.add("output", started, std::max(finished, receipt.value("read").toInteger()));
    const auto bytes = readFile(workspace.onlyEntry().path);
    QImage expected;
    require(!canvas.renderExport(expected) && expected != image, "Unexpected editor pixels");
    verifyImageOutput(sample, bytes, expected, path, receipt);
    window->close();
    waitFor([&] { return window.isNull(); }, "Editor failed to close");
    workspace.stop();
}
} // namespace HuhuCapture::Tests::Performance
