#include "ui/qt/EditorCanvas.h"

#include "core/MosaicPixels.h"
#include <QApplication>
#include <QColorSpace>
#include <QEvent>
#include <QFocusEvent>
#include <QInputMethod>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QTextCursor>
#include <QThread>
#include <QTimer>
#include <QWheelEvent>
#include <QWindow>
#include <algorithm>
#include <cmath>
#include <new>

namespace HuhuCapture::UI::Qt {
namespace {
constexpr auto index(EditorTool tool) noexcept { return static_cast<std::size_t>(tool); }
EditorFailure renderFailure(QtAnnotationRenderer::Status status = QtAnnotationRenderer::Status::RenderFailure)
{ return {EditorFailure::Code::RenderFailed, status}; }
bool canRepaintLocally(const QImage& image, qreal zoom, qreal dpr) noexcept
{
    const int extent = (std::max)(image.width(), image.height());
    if (extent > 32767) return false; // Outside signed 16.16.

    // At 1:1 and power-of-two enlargements centers stay clear of ties.
    // Reductions such as 1/8 can hit a boundary on every sample.
    int exponent{};
    if (zoom >= 1 && std::frexp(zoom, &exponent) == .5) return true;
    if (image.format() != QImage::Format_ARGB32 || dpr != std::floor(dpr)) return false;

    // Qt's straight-ARGB raster path samples at pixel centers. It biases
    // the inverse transform down one 16.16 unit, then truncates the step.
    // A new clip can restart that step anywhere along the scan line.
    // Admit a partial paint only if even the longest run and a restart
    // must choose the same source pixel at every destination coordinate.
    constexpr qreal unit = 1.0 / 65536;
    const auto length = qCeil(extent * zoom);
    const auto step = 1 / zoom;
    // Round nearly integral step counts down too. Bound the initial bias,
    // truncation and floating-point error by three units in total.
    const auto drift = step - std::floor(step / unit - unit) * unit;
    const auto worst = length * drift + 3 * unit;
    for (int x = 0; x < length; ++x) {
        const auto sample = (x + .5) / zoom;
        if (std::floor(sample - worst) != std::floor(sample - unit / 2)) return false;
    }
    return true;
}

bool supportedImage(const QImage& image) noexcept
{
    switch (image.format()) {
    case QImage::Format_RGB32: case QImage::Format_ARGB32: case QImage::Format_ARGB32_Premultiplied:
    case QImage::Format_RGBX8888: case QImage::Format_RGBA8888: case QImage::Format_RGBA8888_Premultiplied:
        return true;
    default: return false;
    }
}
}

EditorCanvas::EditorCanvas(QWidget* parent) : QWidget(parent), document_(std::make_unique<Document>())
{
    setObjectName(QStringLiteral("editorCanvas"));
    setFocusPolicy(::Qt::StrongFocus);
    setMouseTracking(true);
    setAttribute(::Qt::WA_InputMethodEnabled);
    for (const auto tool : editorTools) styles_[index(tool)] = defaultToolStyle(tool);
    textEditor_ = new QPlainTextEdit(this);
    textEditor_->setObjectName(QStringLiteral("shapeTextEditor"));
    textEditor_->setFrameShape(QFrame::NoFrame);
    textEditor_->setLineWrapMode(QPlainTextEdit::NoWrap);
    textEditor_->setHorizontalScrollBarPolicy(::Qt::ScrollBarAlwaysOff);
    textEditor_->setVerticalScrollBarPolicy(::Qt::ScrollBarAlwaysOff);
    textEditor_->document()->setDocumentMargin(0);
    textEditor_->setStyleSheet(QStringLiteral("QPlainTextEdit { background: transparent; border: 0; padding: 0; }"));
    textEditor_->viewport()->setAutoFillBackground(false);
    textEditor_->installEventFilter(this);
    textEditor_->hide();
    connect(textEditor_, &QPlainTextEdit::textChanged, this, [this] {
        if (!editing_) return;
        editing_->textModel()->setText(textEditor_->toPlainText().toStdWString());
        if (!editing_->refreshTextLayout()) emit operationFailed(renderFailure(QtAnnotationRenderer::Status::FontUnavailable));
        updateTextEditorGeometry();
        update();
    });
}

EditorCanvas::~EditorCanvas()
{
    // Hide/unfocus the reusable input before destroying the history it borrows.
    disconnect(textEditor_, nullptr, this, nullptr);
    editing_ = selected_ = hovered_ = pressed_ = previousClickCreated_ = nullptr;
    textEditor_->removeEventFilter(this);
}

EditorFailure EditorCanvas::loadImage(const QImage& image)
{
    if (QThread::currentThread() != thread()) return {EditorFailure::Code::InvalidOperation};
    if (hasImage()) return {EditorFailure::Code::ImageAlreadyLoaded};
    if (image.isNull() || !Core::pixelLayout(image.width(), image.height(), 4))
        return {EditorFailure::Code::InvalidImage};
    try {
        // Unchanged 32-bit source bytes survive export. Other decoder formats
        // normalize once at the boundary, not on every paint or pointer move.
        auto owned = supportedImage(image) ? image.copy() : image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (owned.isNull()) return {EditorFailure::Code::OutOfMemory};
        owned.setDevicePixelRatio(1);
        original_ = std::move(owned);
        updateCanvasGeometry();
        update();
        return {};
    } catch (const std::bad_alloc&) { return {EditorFailure::Code::OutOfMemory}; }
}

EditorToolStyle EditorCanvas::toolStyle(EditorTool tool) const noexcept
{ return index(tool) < styles_.size() ? styles_[index(tool)] : EditorToolStyle{}; }

void EditorCanvas::setTool(EditorTool tool)
{
    if (!interactionEnabled_ || index(tool) >= styles_.size() || tool_ == tool) return;
    cancelPointerGesture();
    finishTextEditing();
    tool_ = tool;
    selected_ = hovered_ = nullptr;
    hoverHandle_ = -1;
    numberWheelPreview_ = false;
    setCursor(tool == EditorTool::None ? ::Qt::ArrowCursor : ::Qt::CrossCursor);
    update();
    emit toolChanged(tool_);
}

void EditorCanvas::setToolStyle(EditorTool tool, EditorToolStyle style)
{
    if (!interactionEnabled_ || index(tool) >= styles_.size()) return;
    style = normalizedToolStyle(tool, style);
    if (styles_[index(tool)] == style) return;
    styles_[index(tool)] = style;
    if (tool == EditorTool::Text && editing_) {
        editing_->setTextStyle(style, static_cast<float>(devicePixelRatioF()));
        updateTextEditorGeometry();
        update();
    }
    emit toolStyleChanged(tool, style);
}

void EditorCanvas::setTranslator(EditorTranslator translator) { translator_ = std::move(translator); }
QString EditorCanvas::translated(QStringView key) const { return translator_ ? translator_(key) : key.toString(); }

void EditorCanvas::setInteractionEnabled(bool enabled)
{
    if (interactionEnabled_ == enabled) return;
    if (!enabled) { cancelPointerGesture(); finishTextEditing(); }
    interactionEnabled_ = enabled;
    textEditor_->setReadOnly(!enabled);
    // A paint during output omits the handles. A short operation can finish
    // without one, leaving the existing handles intact.
    if (enabled && paintedWhileDisabled_) {
        paintedWhileDisabled_ = false;
        if (hovered_ || selected_) update();
    }
    setCursor(enabled ? (tool_ == EditorTool::None ? ::Qt::ArrowCursor : ::Qt::CrossCursor) : ::Qt::ArrowCursor);
}

void EditorCanvas::setPureImageMode(bool pure)
{
    if (!interactionEnabled_ || pureImage_ == pure) return;
    if (pure) { setTool(EditorTool::None); cancelPointerGesture(); finishTextEditing(); }
    pureImage_ = pure;
    update();
    emit pureImageModeChanged(pure);
}

void EditorCanvas::setAnnotationPanelVisible(bool visible) { panelVisible_ = visible; update(); }
qreal EditorCanvas::sourceToViewScale() const noexcept { return zoom_ / devicePixelRatioF(); }
QPointF EditorCanvas::sourceToView(QPointF point) const noexcept { return point * sourceToViewScale(); }
QPointF EditorCanvas::viewToSource(QPointF point) const noexcept { return point / sourceToViewScale(); }

void EditorCanvas::setZoom(qreal requested, QPointF viewAnchor)
{
    if (!hasImage() || pointerGestureActive() || !std::isfinite(requested) || requested <= 0) return;
    const auto maximum = (std::max)(1.0, (std::min)(8.0, 16000.0 / (std::max)(original_.width(), original_.height())));
    const qreal next = std::clamp(requested, panelVisible_ ? .01 : .1, maximum);
    if (qFuzzyCompare(next, zoom_)) return;
    const auto previous = zoom_;
    zoom_ = next;
    updateCanvasGeometry();
    updateTextEditorGeometry();
    update();
    emit viewChanged(previous, zoom_, viewAnchor);
}

QSize EditorCanvas::sizeHint() const
{
    return hasImage() ? QSize(qCeil(original_.width() * sourceToViewScale()),
        qCeil(original_.height() * sourceToViewScale())) : QSize(1, 1);
}

void EditorCanvas::updateCanvasGeometry()
{
    localPreview_ = canRepaintLocally(original_, zoom_, devicePixelRatioF());
    setFixedSize(sizeHint());
    updateGeometry();
}
Editor::EditorPoint EditorCanvas::imagePoint(QPointF position) const noexcept
{
    const auto source = viewToSource(position);
    return {static_cast<float>(std::round(source.x())), static_cast<float>(std::round(source.y()))};
}
bool EditorCanvas::insideImage(QPointF position) const noexcept
{
    const auto source = viewToSource(position);
    return hasImage() && source.x() >= 0 && source.y() >= 0 &&
        source.x() < original_.width() && source.y() < original_.height();
}

QRegion EditorCanvas::previewRegion(const EditorShape& shape, EditorShape::Preview part) const
{
    if (!localPreview_) return rect();
    try {
        const auto view = rect();
        const auto scale = sourceToViewScale();
        const auto dpi = devicePixelRatioF();
        const auto damage = shape.previewRegion(view, scale, dpi, part);
        const auto items = document_->activeItems();
        // Clipping hundreds of overlapping outlines against each separate
        // strip or handle can cost more than painting the whole canvas.
        // Only widen damage. Stop counting once a majority is decided.
        if (damage.rectCount() > 1 && items.size() >= 64) {
            auto hitsNeeded = items.size() / 2 + 1;
            auto missesNeeded = items.size() - hitsNeeded + 1;
            for (const auto& item : items) {
                if (item->intersectsPreview(damage, view, scale, dpi)) {
                    if (--hitsNeeded == 0) return view;
                } else if (--missesNeeded == 0) {
                    break;
                }
            }
        }
        return damage;
    } catch (const std::bad_alloc&) {
        return rect();
    }
}

void EditorCanvas::resolveHover(QPointF position)
{
    const auto* previous = hovered_;
    hovered_ = nullptr;
    hoverHandle_ = -1;
    if (tool_ != EditorTool::None && insideImage(position)) {
        const auto shapes = document_->activeItems();
        for (auto it = shapes.rbegin(); it != shapes.rend(); ++it) {
            const auto handle = it->get()->hitTest(imagePoint(position), static_cast<float>(devicePixelRatioF()), static_cast<float>(zoom_));
            if (handle >= 0) { hovered_ = it->get(); hoverHandle_ = handle; break; }
        }
    }
    // The cursor depends on the hit handle, but paintHandles draws every
    // handle. Invalidate both targets before setCursor can dispatch events.
    if (previous != hovered_) {
        if (previous) update(previewRegion(*previous, EditorShape::Preview::Handles));
        if (hovered_) update(previewRegion(*hovered_, EditorShape::Preview::Handles));
    }
    setCursor(hovered_ ? hovered_->cursorForHandle(hoverHandle_) :
        (tool_ == EditorTool::None ? ::Qt::ArrowCursor : ::Qt::CrossCursor));
}

void EditorCanvas::selectShape(EditorShape* shape)
{
    if (shape == selected_) return;
    if (selected_) update(previewRegion(*selected_, EditorShape::Preview::Handles));
    selected_ = shape;
    if (selected_) update(previewRegion(*selected_, EditorShape::Preview::Handles));
}

void EditorCanvas::releaseBorrow(EditorShape* shape)
{
    // Called during HistoryStack mutation: no recursive erase/undo here.
    if (shape == selected_) selected_ = nullptr;
    if (shape == editing_) detachTextEditor();
    if (shape == hovered_) { hovered_ = nullptr; hoverHandle_ = -1; numberWheelPreview_ = false; }
    if (shape == pressed_) pressed_ = nullptr;
    if (shape == previousClickCreated_) previousClickCreated_ = nullptr;
}

bool EditorCanvas::removeShape(EditorShape* shape)
{
    if (!shape || !document_->erase(shape, [this](auto* removed) { releaseBorrow(removed); })) return false;
    notifyStructure();
    return true;
}

void EditorCanvas::notifyStructure(const QRegion& damage)
{
    if (damage.isEmpty()) update();
    else update(damage);
    emit historyChanged();
    emit annotationsChanged();
}

bool EditorCanvas::undo()
{
    if (!interactionEnabled_) return false;
    cancelPointerGesture();
    finishTextEditing();
    if (!canUndo()) return false;
    const auto damage = previewRegion(*document_->activeItems().back().get());
    if (!document_->undo([this](auto* removed) { releaseBorrow(removed); })) return false;
    notifyStructure(damage);
    return true;
}

bool EditorCanvas::redo()
{
    if (!interactionEnabled_) return false;
    cancelPointerGesture();
    finishTextEditing();
    const auto* restored = document_->redo();
    if (!restored) return false;
    notifyStructure(previewRegion(*restored));
    return true;
}

bool EditorCanvas::deleteSelection()
{
    if (!interactionEnabled_ || editing_ || pointerGestureActive()) return false;
    // Preserve hover-to-delete when nothing was explicitly selected. Pointer
    // motion never overrides the object the user just drew or clicked.
    return !pureImage_ && removeShape(selected_ ? selected_ : hovered_);
}
bool EditorCanvas::deleteAnnotation(std::uint64_t number)
{
    if (!interactionEnabled_ || pointerGestureActive()) return false;
    return removeShape(document_->findAnnotation(number));
}
bool EditorCanvas::selectAnnotation(std::uint64_t number, bool focusEditor)
{
    if (!interactionEnabled_ || pointerGestureActive() || !document_->selectAnnotation(number)) return false;
    selectShape(document_->findAnnotation(number));
    update();
    emit annotationSelected(number, focusEditor);
    return true;
}
bool EditorCanvas::setAnnotationNote(std::uint64_t number, const QString& value)
{
    if (!interactionEnabled_) return false;
    auto* shape = document_->findAnnotation(number);
    if (!shape) return false;
    auto text = value.toStdWString();
    if (shape->annotationModel()->note() == text) return true;
    shape->annotationModel()->setNote(std::move(text));
    emit annotationNoteChanged(number);
    return true;
}

void EditorCanvas::startTextEditing(EditorShape* shape)
{
    if (!shape || !shape->textModel()) return;
    if (editing_ == shape) { textEditor_->setFocus(); return; }
    finishTextEditing();
    shape->setTextStyle(toolStyle(EditorTool::Text), static_cast<float>(devicePixelRatioF()));
    shape->textModel()->startEditing();
    editing_ = shape;
    {
        const QSignalBlocker blocked(textEditor_);
        textEditor_->setPlainText(QString::fromStdWString(shape->textModel()->text()));
    }
    updateTextEditorGeometry();
    textEditor_->show();
    textEditor_->raise();
    textEditor_->setFocus(::Qt::MouseFocusReason);
    auto cursor = textEditor_->textCursor();
    cursor.movePosition(QTextCursor::End);
    textEditor_->setTextCursor(cursor);
    update();
}

void EditorCanvas::detachTextEditor()
{
    if (!editing_) return;
    editing_->textModel()->finishEditing();
    editing_ = nullptr; // Hide may synchronously dispatch FocusOut.
    textEditor_->hide();
}

void EditorCanvas::finishTextEditing()
{
    if (!editing_) return;
    QGuiApplication::inputMethod()->commit();
    auto* shape = editing_;
    shape->textModel()->setText(textEditor_->toPlainText().toStdWString());
    shape->refreshTextLayout();
    const bool empty = shape->textModel()->text().empty();
    const auto ticket = document_->ticket(shape);
    detachTextEditor();
    if (empty) QTimer::singleShot(0, this, [this, ticket] {
        if (auto* current = ticket.get(); current && current != editing_ && current->textModel()->text().empty())
            removeShape(current);
    });
    update();
}

void EditorCanvas::updateTextEditorGeometry()
{
    if (!editing_) return;
    const auto* text = editing_->textModel();
    const auto& b = text->bounds();
    const auto topLeft = sourceToView({b.left + text->padding(), b.top + text->padding()});
    const qreal scale = sourceToViewScale();
    auto font = this->font();
    font.setPointSizeF(text->style().fontSize * scale * 72.0 / logicalDpiY());
    font.setWeight(text->style().bold ? QFont::Bold : QFont::Normal);
    font.setItalic(text->style().italic);
    textEditor_->setFont(font);
    auto palette = textEditor_->palette();
    palette.setColor(QPalette::Text, editorColor(text->style().rgba));
    palette.setColor(QPalette::Base, ::Qt::transparent);
    textEditor_->setPalette(palette);
    const qreal contentWidth = (std::max)(2.0, (b.right - b.left - 2 * text->padding()) * scale);
    const qreal contentHeight = (std::max)(font.pointSizeF() * logicalDpiY() / 72.0 * 1.5,
        (b.bottom - b.top - 2 * text->padding()) * scale);
    // Reserve caret width; the image parent clips text that exceeds its edges.
    textEditor_->setGeometry(qFloor(topLeft.x()), qFloor(topLeft.y()), qCeil(contentWidth) + 3, qCeil(contentHeight) + 2);
}

namespace {
template<class Items>
bool buildMosaicFor(EditorShape& shape, const QImage& original, const Items& items)
{
    const int block = (std::max)(6, qRound(shape.pixelStyle().value / 3));
    const auto region = shape.effectBounds().adjusted(-block, -block, block + 1, block + 1)
        .intersected(QRectF(0, 0, original.width(), original.height())).toAlignedRect();
    // Moving an existing mask entirely outside the image remains legal. It
    // contributes no pixels and must not make an otherwise valid export fail.
    if (region.isEmpty()) return true;
    auto local = original.copy(region);
    if (local.isNull()) return false;
    // A local source rectangle, not a full-frame readback for every move.
    {
        QPainter painter(&local);
        if (!painter.isActive()) return false;
        painter.translate(-region.topLeft());
        for (const auto& item : items) {
            if (item.get() == &shape) break;
            if (!item->paint(painter, original, true)) return false;
        }
        if (!painter.end()) return false;
    }
    if (!Core::mosaicPixels({local.bits(), static_cast<std::size_t>(local.sizeInBytes())},
        static_cast<std::size_t>(local.bytesPerLine()), local.width(), local.height(), block)) return false;
    shape.setMosaic(std::move(local), region.topLeft());
    return true;
}

} // namespace

bool EditorCanvas::buildMosaic(EditorShape& shape)
{ return buildMosaicFor(shape, original_, document_->activeItems()); }

EditorFailure EditorCanvas::snapshotExport(ExportSnapshot& snapshot, QtAnnotationRenderer::Options options)
{
    if (QThread::currentThread() != thread() || !hasImage() || pointerGestureActive())
        return {EditorFailure::Code::InvalidOperation};
    try {
        finishTextEditing();
        ExportSnapshot candidate;
        candidate.original = original_; // loadImage already owns the pixels.
        candidate.shapes.reserve(document_->activeCount());
        for (const auto& shape : document_->activeItems())
            candidate.shapes.push_back(shape->exportSnapshot());
        candidate.notes = document_->annotationNotes();
        if (options.title.isEmpty()) options.title = translated(u"annotation.title");
        if (options.emptyNoteText.isEmpty()) options.emptyNoteText = translated(u"annotation.empty");
        if (options.font.family().isEmpty()) options.font = font();
        candidate.options = std::move(options);
        snapshot = std::move(candidate);
        return {};
    } catch (const std::bad_alloc&) { return {EditorFailure::Code::OutOfMemory}; }
}

EditorFailure EditorCanvas::renderSnapshot(const ExportSnapshot& snapshot, QImage& output, std::stop_token stop)
{
    if (snapshot.original.isNull() || stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
    try {
        std::vector<std::unique_ptr<EditorShape>> shapes;
        shapes.reserve(snapshot.shapes.size());
        for (const auto& item : snapshot.shapes) {
            if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
            shapes.push_back(std::make_unique<EditorShape>(item));
        }
        for (const auto& item : shapes) {
            if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
            if (item->tool() == EditorTool::Mosaic && !item->effectReady() &&
                !buildMosaicFor(*item, snapshot.original, shapes)) return renderFailure();
        }
        // The unedited source is immutable. Avoid an unnecessary full copy
        // before the annotation renderer makes the final owned result.
        QImage composed = snapshot.shapes.empty() ? snapshot.original : snapshot.original.copy();
        if (composed.isNull()) return {EditorFailure::Code::OutOfMemory};
        if (!shapes.empty()) {
            QPainter painter(&composed);
            if (!painter.isActive()) return renderFailure();
            for (const auto& shape : shapes) {
                if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
                if (!shape->paint(painter, snapshot.original, true)) return renderFailure();
            }
            if (!painter.end()) return renderFailure();
        }
        if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
        QtAnnotationRenderer::Plan plan;
        auto result = QtAnnotationRenderer::makePlan(composed.size(), snapshot.notes, snapshot.options, plan);
        if (result != QtAnnotationRenderer::Status::Ok) return renderFailure(result);
        if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
        QImage rendered;
        result = QtAnnotationRenderer::render(composed, plan, rendered);
        if (result != QtAnnotationRenderer::Status::Ok) return renderFailure(result);
        if (stop.stop_requested()) return {EditorFailure::Code::InvalidOperation};
        output = std::move(rendered);
        return {};
    } catch (const std::bad_alloc&) { return {EditorFailure::Code::OutOfMemory}; }
}

EditorFailure EditorCanvas::renderExport(QImage& output, QtAnnotationRenderer::Options options)
{
    ExportSnapshot snapshot;
    if (const auto error = snapshotExport(snapshot, std::move(options))) return error;
    return renderSnapshot(snapshot, output);
}

void EditorCanvas::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().brush(QPalette::Base));
    if (!hasImage()) return;
    painter.scale(sourceToViewScale(), sourceToViewScale());
    painter.setClipRect(QRect(0, 0, original_.width(), original_.height()));
    painter.drawImage(QPoint(0, 0), original_);
    const auto& area = event->region();
    const auto view = rect();
    const bool full = !localPreview_ || area == view;
    const auto scale = sourceToViewScale();
    const auto ratio = devicePixelRatioF();
    for (const auto& shape : document_->activeItems()) {
        if (full || shape->intersectsPreview(area, view, scale, ratio)) shape->paint(painter, original_);
    }
    if (!interactionEnabled_) {
        paintedWhileDisabled_ = true;
    } else if (!pureImage_) {
        const auto dpi = static_cast<float>(devicePixelRatioF());
        const auto zoom = static_cast<float>(zoom_);
        // The shared note editor keeps its selected region visible even when
        // the pointer has left the image. Hover handles pause during a drag.
        if (!pointerGestureActive() && selected_ && selected_ != hovered_ &&
            (!selected_->annotationModel() || panelVisible_))
            selected_->paintHandles(painter, dpi, zoom);
        if (!pointerGestureActive() && hovered_ && !(numberWheelPreview_ && hovered_->tool() == EditorTool::Number))
            hovered_->paintHandles(painter, dpi, zoom);
    }
}

void EditorCanvas::mousePressEvent(QMouseEvent* event)
{
    if (!interactionEnabled_ || !hasImage()) { event->ignore(); return; }
    if (event->button() == ::Qt::RightButton) { setPureImageMode(!pureImage_); event->accept(); return; }
    if (event->button() != ::Qt::LeftButton || !insideImage(event->position())) { event->ignore(); return; }
    if (pureImage_) setPureImageMode(false);
    previousClickCreated_ = nullptr;
    pressPosition_ = event->position();
    pressGlobal_ = event->globalPosition().toPoint();
    dragged_ = false;
    if (tool_ == EditorTool::None) {
        finishTextEditing();
        movingWindow_ = true;
        windowPosition_ = window()->pos();
        auto* native = window()->windowHandle();
        nativeWindowMove_ = native && native->startSystemMove();
        if (!nativeWindowMove_) grabMouse();
        emit pointerGestureChanged(true);
        return;
    }
    // An outside press finishes ordinary text; it must not create an empty new
    // shape under the same event or steal the text widget's selection gestures.
    if (editing_) { finishTextEditing(); setFocus(); event->accept(); return; }
    setFocus(::Qt::MouseFocusReason);
    resolveHover(event->position());
    if (hovered_ && hovered_->textModel() && hoverHandle_ == static_cast<int>(Editor::TextHandle::Edit)) {
        selectShape(hovered_);
        startTextEditing(hovered_);
        return;
    }
    newlyCreated_ = !hovered_;
    try {
        if (!hovered_) {
            const auto number = tool_ == EditorTool::Annotation ? document_->allocateAnnotationId() :
                tool_ == EditorTool::Number ? document_->nextOrdinaryNumber() : std::optional<std::uint64_t>{0};
            if (!number) { emit operationFailed({EditorFailure::Code::InvalidOperation}); return; }
            auto shape = std::make_unique<EditorShape>(tool_, toolStyle(tool_), static_cast<float>(devicePixelRatioF()),
                static_cast<float>(zoom_), original_.size(), *number, font());
            hovered_ = document_->append(std::move(shape), [this](auto* removed) { releaseBorrow(removed); });
            if (!hovered_) { emit operationFailed({EditorFailure::Code::InvalidOperation}); return; }
            hoverHandle_ = -1;
        }
        selectShape(hovered_);
        pressed_ = hovered_;
        pressed_->beginGesture(imagePoint(event->position()), hoverHandle_, event->modifiers().testFlag(::Qt::ShiftModifier));
        if (pressed_->textModel() && newlyCreated_) {
            pressed_->finishGesture();
            pressed_ = nullptr;
            startTextEditing(hovered_);
            notifyStructure();
            return;
        }
        grabMouse();
        emit pointerGestureChanged(true);
        if (newlyCreated_) notifyStructure();
        if (const auto* annotation = pressed_ ? pressed_->annotationModel() : nullptr) {
            document_->selectAnnotation(annotation->number());
            // Select on press, but never transfer focus or fit the viewport
            // until the captured gesture has ended.
            emit annotationSelected(annotation->number(), false);
        }
        if (pressed_ && !newlyCreated_) update(previewRegion(*pressed_, EditorShape::Preview::Handles));
        else update();
    } catch (const std::bad_alloc&) {
        cancelPointerGesture();
        emit operationFailed({EditorFailure::Code::OutOfMemory});
    }
}

void EditorCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (!interactionEnabled_) return;
    const bool restoreNumberHandles = numberWheelPreview_;
    numberWheelPreview_ = false;
    if (movingWindow_) {
        if (!event->buttons().testFlag(::Qt::LeftButton)) { finishPointer(true); return; }
        if (!nativeWindowMove_) window()->move(windowPosition_ + event->globalPosition().toPoint() - pressGlobal_);
        return;
    }
    if (pressed_) {
        if (!event->buttons().testFlag(::Qt::LeftButton)) { cancelPointerGesture(); return; }
        dragged_ = dragged_ || event->position() != pressPosition_;
        const auto previousValue = pressed_->pixelStyle().value;
        const bool local = localPreview_ && !newlyCreated_ && pressed_->hasBoxPreview();
        if (local) update(previewRegion(*pressed_));
        pressed_->drag(imagePoint(event->position()), event->modifiers().testFlag(::Qt::ShiftModifier),
            static_cast<float>(devicePixelRatioF()));
        if (local) {
            update(previewRegion(*pressed_));
            return;
        }
        if (pressed_->tool() == EditorTool::Number && pressed_->pixelStyle().value != previousValue) {
            auto style = toolStyle(EditorTool::Number);
            style.value = pressed_->pixelStyle().value / static_cast<float>(devicePixelRatioF());
            setToolStyle(EditorTool::Number, style);
        }
        update();
        return;
    }
    resolveHover(event->position());
    if (restoreNumberHandles) update();
}

void EditorCanvas::finishPointer(bool cancelled)
{
    if (!pointerGestureActive()) return;
    auto* shape = pressed_;
    const bool created = newlyCreated_;
    const bool moved = dragged_;
    const auto damage = shape && !created && !cancelled ?
        previewRegion(*shape, EditorShape::Preview::Handles) : QRegion{};
    pressed_ = nullptr;
    newlyCreated_ = dragged_ = movingWindow_ = nativeWindowMove_ = false;
    if (QWidget::mouseGrabber() == this) releaseMouse();
    previousClickCreated_ = nullptr;
    if (shape) {
        const bool discard = created && (cancelled || (!moved && !shape->validWithoutDrag()) || !shape->hasValidRegion());
        if (discard) removeShape(shape);
        else {
            shape->finishGesture();
            if (shape->tool() == EditorTool::Mosaic && !buildMosaic(*shape)) emit operationFailed(renderFailure());
            if (created) previousClickCreated_ = shape;
            if (const auto* annotation = shape->annotationModel())
                selectAnnotation(annotation->number(), !cancelled && (created || !moved));
        }
    }
    if (damage.isEmpty()) update();
    else update(damage);
    emit pointerGestureChanged(false);
}

void EditorCanvas::cancelPointerGesture() { finishPointer(true); }
void EditorCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == ::Qt::LeftButton) { finishPointer(false); event->accept(); }
    else event->ignore();
}

void EditorCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != ::Qt::LeftButton || !interactionEnabled_ || editing_ ||
        tool_ == EditorTool::Annotation || (hovered_ && hovered_->annotationModel())) {
        mousePressEvent(event);
        return;
    }
    cancelPointerGesture();
    if (previousClickCreated_) undo();
    previousClickCreated_ = nullptr;
    emit outputRequested(OutputIntent::Clipboard);
}

void EditorCanvas::wheelEvent(QWheelEvent* event)
{
    if (!interactionEnabled_ || pointerGestureActive()) { event->ignore(); return; }
    const auto delta = event->angleDelta().y();
    if (!delta) { event->ignore(); return; }
    if (event->modifiers().testFlag(::Qt::ControlModifier)) {
        setZoom(zoom_ * (delta > 0 ? 1.1 : 1 / 1.1), event->position());
        event->accept();
        return;
    }
    // Keep the current wheel target until pointer motion. A marker's resize
    // handle moves as its radius changes; re-hitting after each wheel event
    // would unexpectedly stop a continuous resize after only a few steps.
    if (!insideImage(event->position()) || !hovered_) { event->ignore(); return; }
    const auto tool = hovered_->tool();
    if ((tool != EditorTool::Rectangle && tool != EditorTool::Ellipse && tool != EditorTool::Arrow && tool != EditorTool::Number) ||
        ((tool == EditorTool::Rectangle || tool == EditorTool::Ellipse) && hovered_->pixelStyle().filled)) {
        event->ignore(); return;
    }
    const auto dpi = static_cast<float>(devicePixelRatioF());
    if (tool == EditorTool::Number) numberWheelPreview_ = true;
    const float step = tool == EditorTool::Number ? 1.f : dpi;
    auto style = toolStyle(tool);
    style.value = (hovered_->pixelStyle().value + (delta > 0 ? step : -step)) / dpi;
    style = normalizedToolStyle(tool, style);
    hovered_->setPixelValue(style.value * dpi);
    setToolStyle(tool, style);
    update();
    event->accept();
}

void EditorCanvas::keyPressEvent(QKeyEvent* event)
{
    if (!interactionEnabled_ && event->key() == ::Qt::Key_Escape) {
        event->accept(); emit closeRequested(); return;
    }
    if (!interactionEnabled_ || editing_) { event->ignore(); return; }
    const bool control = event->modifiers().testFlag(::Qt::ControlModifier);
#ifdef Q_OS_MACOS
    if (event->matches(QKeySequence::Redo)) { redo(); event->accept(); return; }
#endif
    if (control && event->key() == ::Qt::Key_Z) undo();
    else if (control && event->key() == ::Qt::Key_Y) redo();
    else if (control && event->key() == ::Qt::Key_C) emit outputRequested(OutputIntent::Clipboard);
    else if (control && event->key() == ::Qt::Key_S) emit outputRequested(OutputIntent::SaveAs);
    else if (event->key() == ::Qt::Key_Return || event->key() == ::Qt::Key_Enter) emit outputRequested(OutputIntent::Clipboard);
    else if (event->key() == ::Qt::Key_Delete || event->key() == ::Qt::Key_Backspace) {
        if (!event->isAutoRepeat()) deleteSelection();
    }
    else if (event->key() == ::Qt::Key_Escape) emit closeRequested();
    else { event->ignore(); return; }
    event->accept();
}

void EditorCanvas::leaveEvent(QEvent* event)
{
    if (!pointerGestureActive() && !editing_) { hovered_ = nullptr; hoverHandle_ = -1; update(); }
    QWidget::leaveEvent(event);
}
void EditorCanvas::focusOutEvent(QFocusEvent* event)
{
    if (pressed_ && pressed_->annotationModel()) cancelPointerGesture();
    QWidget::focusOutEvent(event);
}
bool EditorCanvas::event(QEvent* event)
{
    if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::WindowDeactivate) cancelPointerGesture();
    if (event->type() == QEvent::DevicePixelRatioChange) {
        updateCanvasGeometry();
        updateTextEditorGeometry();
        update();
        emit displayScaleChanged();
    }
    return QWidget::event(event);
}
bool EditorCanvas::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == textEditor_) {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == ::Qt::Key_Escape) {
            finishTextEditing();
            setFocus();
            return true;
        }
        if (event->type() == QEvent::FocusOut && editing_) {
            // Qt can transfer focus to the canvas before delivering its press.
            // Keep the binding until that press can finish the existing input;
            // otherwise one outside click would also create a new empty text.
            // A ticket prevents a late FocusOut from ending a newer session.
            const auto ticket = document_->ticket(editing_);
            QTimer::singleShot(0, this, [this, ticket] {
                if (editing_ && editing_ == ticket.get() && !textEditor_->hasFocus()) finishTextEditing();
            });
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace HuhuCapture::UI::Qt
