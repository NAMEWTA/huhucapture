#include "ui/qt/EditorWindow.h"
#include "ui/qt/ToolbarControls.h"

#include "ui/toolbars/ToolbarMetrics.h"
#include <QAbstractListModel>
#include <QApplication>
#include <QCloseEvent>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QInputMethod>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QPlainTextEdit>
#include <QPointer>
#include <QResource>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <utility>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyledItemDelegate>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <vector>

namespace HuhuCapture::UI::Qt {
namespace {
using ToolbarControls::buttonSize;
using ToolbarControls::iconSize;
using ToolbarControls::iconFontFamily;
using ToolbarControls::EditorIcon;
using ToolbarControls::ToolbarStrip;
using ToolbarControls::ToolbarDivider;
using ToolbarControls::makeButton;
constexpr auto index(OutputIntent intent) { return static_cast<std::size_t>(intent); }

constexpr int imageFrameInset = 2;
constexpr QSize imageFrameExtra(2 * imageFrameInset, 2 * imageFrameInset);
constexpr int editorSpacing = 2;
constexpr int notePanelSpacing = 10;

class ImageFrame final : public QWidget {
public:
    explicit ImageFrame(EditorCanvas* canvas)
    {
        setAttribute(::Qt::WA_OpaquePaintEvent);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(imageFrameInset, imageFrameInset, imageFrameInset, imageFrameInset);
        layout->setSizeConstraint(QLayout::SetFixedSize);
        layout->addWidget(canvas);
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(24, 34, 46));
        painter.fillRect(rect().adjusted(1, 1, -1, -1), ::Qt::white);
    }
};

class NotesModel final : public QAbstractListModel {
public:
    struct Row {
        quint64 number{};
        QString preview;
        bool empty{};
        mutable int layoutWidth{-1};
        mutable QFont font;
        mutable std::unique_ptr<QTextLayout> layout;
    };
    explicit NotesModel(QObject* parent) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(rows_.size()); }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
        const auto& row = rows_[static_cast<std::size_t>(index.row())];
        if (role == ::Qt::DisplayRole) return row.empty ? emptyText_ : row.preview;
        if (role == ::Qt::UserRole) return QVariant::fromValue(row.number);
        return {};
    }
    const Row& row(int index) const { return rows_[static_cast<std::size_t>(index)]; }
    QModelIndex find(quint64 number) const
    {
        for (int i = 0; i < rowCount(); ++i) if (row(i).number == number) return index(i);
        return {};
    }
    void setNotes(const std::vector<Core::AnnotationNote>& notes)
    {
        std::vector<Row> next;
        next.reserve(notes.size());
        for (const auto& note : notes) next.push_back(makeRow(note.number, QString::fromStdWString(note.note)));
        beginResetModel(); rows_ = std::move(next); endResetModel();
    }
    void updateNote(quint64 number, const QString& text)
    {
        const auto found = find(number);
        if (!found.isValid()) return;
        rows_[static_cast<std::size_t>(found.row())] = makeRow(number, text);
        emit dataChanged(found, found);
    }
    void setEmptyText(QString text)
    {
        emptyText_ = std::move(text);
        for (auto& row : rows_) row.layout.reset();
        if (rowCount()) emit dataChanged(index(0), index(rowCount() - 1));
    }
private:
    static Row makeRow(quint64 id, const QString& text)
    {
        // Bound the cost of the preview, preserving authored line breaks.
        auto preview = text.left(512);
        if (preview.size() < text.size() && preview.back().isHighSurrogate()) preview.chop(1);
        preview.replace(QChar(u'\n'), QChar(QChar::LineSeparator));
        return {id, std::move(preview), text.trimmed().isEmpty(), -1, {}, {}};
    }
    QString emptyText_;
    std::vector<Row> rows_;
};

constexpr int noteRowHeight = 74;

QFont noteFont(QFont font)
{
    font.setPixelSize(13);
    return font;
}

QRect noteBadge(QRect row, const QString& number, const QFont& badgeFont)
{
    const int width = qCeil((std::max)(28.0, QFontMetricsF(badgeFont).horizontalAdvance(number) + 12));
    return {row.left() + 12, row.top() + 13, width, 28};
}

QRect noteTextRect(QRect row, const QRect& badge)
{
    return {badge.right() + 10, row.top() + 12,
        (std::max)(1, row.right() - badge.right() - 22), row.height() - 24};
}

class NotesDelegate final : public QStyledItemDelegate {
public:
    explicit NotesDelegate(QObject* parent) : QStyledItemDelegate(parent) {}
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {200, noteRowHeight}; }
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto* model = static_cast<const NotesModel*>(index.model());
        const auto& row = model->row(index.row());
        painter->save();
        painter->setClipRect(option.rect);
        painter->setRenderHint(QPainter::Antialiasing);
        const auto bounds = option.rect.adjusted(4, 3, -4, -3);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        painter->setPen(selected ? QPen(QColor(37, 99, 235), 1) : QPen(::Qt::NoPen));
        painter->setBrush(selected ? QColor(239, 246, 255) : QColor(::Qt::white));
        painter->drawRoundedRect(bounds, 6, 6);
        const auto font = noteFont(option.font);
        auto badgeFont = font; badgeFont.setWeight(QFont::DemiBold);
        const QString number = QString::number(row.number);
        const auto badge = noteBadge(option.rect, number, badgeFont);
        const auto color = Core::annotationColor(row.number);
        painter->setPen(::Qt::NoPen); painter->setBrush(QColor::fromRgb(color.backgroundRgb));
        painter->drawRoundedRect(badge, 14, 14);
        painter->setFont(badgeFont); painter->setPen(QColor::fromRgb(color.textRgb));
        painter->drawText(badge, ::Qt::AlignCenter, number);
        if (!selected) {
            const auto textRect = noteTextRect(option.rect, badge);
            if (!row.layout || row.layoutWidth != textRect.width() || row.font != font) {
                row.layout = std::make_unique<QTextLayout>(index.data(::Qt::DisplayRole).toString(), font);
                QTextOption options;
                options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                row.layout->setTextOption(options);
                row.layout->setCacheEnabled(true);
                row.layout->beginLayout();
                qreal y = 0;
                for (int i = 0; i < 3; ++i) {
                    auto line = row.layout->createLine();
                    if (!line.isValid()) break;
                    line.setLineWidth(textRect.width());
                    line.setPosition({0, y});
                    y += line.height();
                }
                row.layout->endLayout();
                row.layoutWidth = textRect.width();
                row.font = font;
            }
            painter->setPen(row.empty ? QColor(100, 116, 139) : QColor(23, 32, 51));
            painter->setClipRect(textRect, ::Qt::IntersectClip);
            row.layout->draw(painter, textRect.topLeft());
        }
        painter->restore();
    }
};

class NotesList final : public QListView {
public:
    explicit NotesList(QWidget* parent) : QListView(parent)
    {
        setObjectName(QStringLiteral("annotationList"));
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(::Qt::ScrollBarAlwaysOff);
        setVerticalScrollMode(ScrollPerPixel);
        setSelectionMode(SingleSelection);
        setEditTriggers(NoEditTriggers);
        setUniformItemSizes(true);
        setStyleSheet(QStringLiteral("QListView { background: #f8fafc; border: none; }"));
        editor = new QPlainTextEdit(viewport());
        editor->setObjectName(QStringLiteral("annotationNoteEditor"));
        editor->setStyleSheet(QStringLiteral("QPlainTextEdit { background: #eff6ff; color: #172033; border: 0; selection-background-color: #bfdbfe; }"));
        editor->setHorizontalScrollBarPolicy(::Qt::ScrollBarAlwaysOff);
        editor->setTabChangesFocus(false);
        editor->setFont(noteFont(font()));
        editor->document()->setDocumentMargin(0);
        editor->hide();
    }

    void setEditingRow(const QModelIndex& index)
    {
        editingRow_ = index;
        placeEditor();
        editor->setVisible(index.isValid());
    }

    QPlainTextEdit* editor{};
protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QListView::resizeEvent(event);
        placeEditor();
    }

    void scrollContentsBy(int dx, int dy) override
    {
        QListView::scrollContentsBy(dx, dy);
        placeEditor();
    }

    void doItemsLayout() override
    {
        QListView::doItemsLayout();
        placeEditor();
    }
private:
    void placeEditor()
    {
        if (!editingRow_.isValid()) return;
        const auto row = visualRect(editingRow_);
        if (!row.isValid()) return;
        auto badgeFont = noteFont(font()); badgeFont.setWeight(QFont::DemiBold);
        editor->setGeometry(noteTextRect(row, noteBadge(row, editingRow_.data(::Qt::UserRole).toString(), badgeFont)));
    }

    QPersistentModelIndex editingRow_;
};

class NotePanel final : public QWidget {
public:
    explicit NotePanel(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("annotationPanel"));
        setMinimumHeight(240); setFixedWidth(340);
        setStyleSheet(QStringLiteral("QWidget#annotationPanel { background: #f8fafc; } QToolButton { border: 0; color: #475569; padding: 4px 8px; } QToolButton:hover { background: #e6f4ff; }"));
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(10, 6, 10, 6);
        layout->setSpacing(3);
        auto* header = new QHBoxLayout;
        header->setContentsMargins(4, 0, 0, 0);
        header->setSpacing(3);
        title = new QLabel(this);
        title->setObjectName(QStringLiteral("annotationTitle"));
        title->setTextFormat(::Qt::PlainText);
        auto titleFont = font(); titleFont.setPixelSize(16); titleFont.setWeight(QFont::DemiBold); title->setFont(titleFont);
        collapse = new QToolButton(this); remove = new QToolButton(this);
        collapse->setObjectName(QStringLiteral("annotationCollapse"));
        remove->setObjectName(QStringLiteral("annotationDelete"));
        collapse->setFocusPolicy(::Qt::NoFocus); remove->setFocusPolicy(::Qt::NoFocus);
        auto small = font(); small.setPixelSize(12);
        collapse->setFont(small); remove->setFont(small);
        collapse->setMinimumHeight(42);
        remove->setMinimumHeight(42);
        remove->setEnabled(false);
        header->addWidget(title, 1);
        header->addWidget(remove);
        header->addWidget(collapse);
        layout->addLayout(header);
        list = new NotesList(this);
        editor = list->editor;
        layout->addWidget(list, 1);
    }

    QLabel* title{};
    QToolButton *collapse{}, *remove{};
    NotesList* list{};
    QPlainTextEdit* editor{};
};

}

struct EditorWindow::State {
    EditorCanvas* canvas{};
    ImageFrame* imageFrame{};
    QScrollArea* scroll{};
    NotePanel* notes{};
    NotesModel* notesModel{};
    ToolbarStrip *main{}, *style{};
    QToolButton *undo{}, *redo{}, *close{}, *save{}, *clipboard{};
    QSlider* slider{};
    std::vector<QToolButton*> mainButtons, toggles, colors;
    QLabel *status{}, *zoomLabel{};
    QTimer* zoomHide{};
    QSize editExtent;
    EditorTranslator translator;
    QString iconFamily;
    std::array<bool, 4> outputs{};
    quint64 nextToken{1}, pendingToken{}, selectedNote{};
    OutputIntent pendingIntent{OutputIntent::Clipboard};
    QPointer<QWidget> previousFocus;
    QPointer<QScreen> placementScreen;
    QPoint placementOrigin;
    qreal fittedZoom{1}, fitLimit{1};
    std::optional<bool> deferredNotesVisibility;
    bool closeAfterOutput{true}, changingNote{}, deferredNotes{}, notesCollapsed{}, initiallyPlaced{};
    bool firstShow{true}, displayGeometryPending{}, displayGeometryScheduled{};
};

EditorWindow::EditorWindow(QWidget* parent)
    : QWidget(parent, ::Qt::Tool | ::Qt::FramelessWindowHint | ::Qt::WindowStaysOnTopHint), state_(std::make_unique<State>())
{
    setObjectName(QStringLiteral("editorWindow"));
#ifdef Q_OS_MACOS
    // Keep an edit or pin visible while the user works in another app.
    setAttribute(::Qt::WA_MacAlwaysShowToolWindow);
#endif
    auto chromeFont = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    chromeFont.setPixelSize(14); chromeFont.setWeight(QFont::Normal); chromeFont.setItalic(false);
    setFont(chromeFont);
    state_->iconFamily = iconFontFamily();
    auto* outer = new QVBoxLayout(this); outer->setContentsMargins(0, 0, 0, 0); outer->setSpacing(editorSpacing);
    auto* content = new QWidget(this);
    auto* contentLayout = new QHBoxLayout(content); contentLayout->setContentsMargins(0, 0, 0, 0); contentLayout->setSpacing(notePanelSpacing);
    state_->canvas = new EditorCanvas;
    state_->imageFrame = new ImageFrame(state_->canvas);
    state_->scroll = new QScrollArea(content); state_->scroll->setObjectName(QStringLiteral("editorScrollArea"));
    state_->scroll->setFrameShape(QFrame::NoFrame); state_->scroll->setWidgetResizable(false);
    state_->scroll->setWidget(state_->imageFrame); state_->scroll->setAlignment(::Qt::AlignLeft | ::Qt::AlignTop);
#ifdef Q_OS_MACOS
    // The native scroll area's minimum size hint can exceed the entire
    // image (88 DIP on macOS). fitToWorkArea sizes both the pin and the
    // editor to the actual frame, with toolbars immediately below it.
    state_->scroll->setMinimumSize(1, 1);
#endif
    state_->scroll->setFocusProxy(state_->canvas);
    contentLayout->addWidget(state_->scroll, 1);
    state_->notes = new NotePanel(content); contentLayout->addWidget(state_->notes); state_->notes->hide();
    state_->notesModel = new NotesModel(this);
    state_->notes->list->setModel(state_->notesModel);
    state_->notes->list->setItemDelegate(new NotesDelegate(this));
    state_->notes->editor->installEventFilter(this);
    state_->notes->list->installEventFilter(this);
    outer->addWidget(content, 1);
    state_->main = new ToolbarStrip(this); state_->main->setObjectName(QStringLiteral("editorMainToolbar")); outer->addWidget(state_->main);
    state_->style = new ToolbarStrip(this); state_->style->setObjectName(QStringLiteral("editorStyleToolbar")); outer->addWidget(state_->style);
    state_->style->hide();
    state_->status = new QLabel(this); state_->status->setObjectName(QStringLiteral("editorStatus"));
    state_->status->setWordWrap(true); state_->status->setMargin(6); state_->status->setStyleSheet(QStringLiteral("color: #a61d24; background: #fff1f0;"));
    outer->addWidget(state_->status); state_->status->hide();
    state_->zoomLabel = new QLabel(state_->scroll->viewport()); state_->zoomLabel->hide();
    state_->zoomLabel->setStyleSheet(QStringLiteral("QLabel { color: white; background: #333333; border-radius: 4px; padding: 4px 8px; }"));
    state_->zoomHide = new QTimer(this); state_->zoomHide->setSingleShot(true); state_->zoomHide->setInterval(800);
    connect(state_->zoomHide, &QTimer::timeout, state_->zoomLabel, &QWidget::hide);
    makeMainToolbar();
    setFocusProxy(state_->canvas);
    connect(state_->canvas, &EditorCanvas::toolChanged, this, [this](EditorTool tool) {
        // A real tool change finishes note input just as WinPin does. Toolbar
        // style controls remain NoFocus and never enter this path, so changing
        // a color or font still preserves the native input cursor/selection.
        if (state_->notes->editor->hasFocus()) {
            QGuiApplication::inputMethod()->commit();
            state_->canvas->setFocus(::Qt::OtherFocusReason);
        }
        for (auto* button : state_->mainButtons) {
            if (!button->isCheckable()) continue;
            button->setChecked(button->property("tool").toInt() == static_cast<int>(tool));
        }
        // The style strip belongs below the image. Reserve its actual wrapped
        // height in the window before the layout can take it from the viewport.
        const auto styleHeight = [this] {
            return state_->style->isHidden() ? 0 : state_->style->heightForWidth(width()) + editorSpacing;
        };
        const int withoutStyle = height() - styleHeight();
        const auto work = screen()->availableGeometry();
        rebuildStyleToolbar();
        if (tool == EditorTool::Annotation) state_->notesCollapsed = false;
        if (tool == EditorTool::Annotation && state_->notes->isHidden()) {
            setNotesVisible(true); // Includes fitting the newly visible panel.
        } else if (qFuzzyCompare(state_->canvas->zoom(), state_->fittedZoom)) {
            fitToWorkArea(state_->fitLimit);
        } else {
            // Keep a user's explicit zoom and existing scrollable viewport.
            resize(width(), (std::min)(work.height(), withoutStyle + styleHeight()));
        }
        if (isVisible() && geometry().bottom() > work.bottom())
            move(x(), (std::max)(work.top(), work.bottom() - height() + 1));
    });
    connect(state_->canvas, &EditorCanvas::toolStyleChanged, this, [this](EditorTool, EditorToolStyle) { updateStyleToolbar(); });
    connect(state_->canvas, &EditorCanvas::historyChanged, this, &EditorWindow::updateActions);
    connect(state_->canvas, &EditorCanvas::annotationsChanged, this, &EditorWindow::syncAnnotations);
    connect(state_->canvas, &EditorCanvas::annotationSelected, this, [this](quint64 number, bool focus) {
        if (state_->canvas->pointerGestureActive()) return;
        state_->notesCollapsed = false;
        setNotesVisible(true);
        if (std::exchange(state_->deferredNotes, false)) syncAnnotations();
        selectNote(number, focus);
    });
    connect(state_->canvas, &EditorCanvas::annotationNoteChanged, this, [this](quint64 number) {
        if (const auto* shape = state_->canvas->document().findAnnotation(number))
            state_->notesModel->updateNote(number, QString::fromStdWString(shape->annotationModel()->note()));
    });
    connect(state_->canvas, &EditorCanvas::pointerGestureChanged, this, [this](bool active) {
        if (!active && state_->deferredNotesVisibility) {
            const bool visible = *state_->deferredNotesVisibility;
            state_->deferredNotesVisibility.reset();
            setNotesVisible(visible);
        }
        if (!active && state_->deferredNotes) { state_->deferredNotes = false; syncAnnotations(); }
        if (!active && state_->displayGeometryPending) scheduleDisplayGeometry();
    });
    connect(state_->canvas, &EditorCanvas::displayScaleChanged, this, &EditorWindow::scheduleDisplayGeometry);
    connect(state_->canvas, &EditorCanvas::pureImageModeChanged, this, [this](bool pure) {
        const bool fitted = qFuzzyCompare(state_->canvas->zoom(), state_->fittedZoom);
        if (pure) state_->editExtent = size();
        state_->main->setVisible(!pure); state_->style->setVisible(!pure && state_->canvas->tool() != EditorTool::None && state_->canvas->tool() != EditorTool::Annotation);
        setNotesVisible(!pure && !state_->notesCollapsed && state_->notesModel->rowCount() > 0);
        if (pure) resize((state_->canvas->sizeHint() + imageFrameExtra).boundedTo(screen()->availableGeometry().size()));
        else if (fitted) fitToWorkArea(state_->fitLimit);
        else if (state_->editExtent.isValid()) resize(state_->editExtent);
    });
    connect(state_->canvas, &EditorCanvas::viewChanged, this, [this](qreal previous, qreal current, QPointF anchor) {
        state_->imageFrame->layout()->activate();
        auto* horizontal = state_->scroll->horizontalScrollBar(); auto* vertical = state_->scroll->verticalScrollBar();
        const auto factor = current / previous;
        // The anchor is in canvas coordinates, already including scroll offset.
        horizontal->setValue(qRound(horizontal->value() + anchor.x() * (factor - 1)));
        vertical->setValue(qRound(vertical->value() + anchor.y() * (factor - 1)));
        state_->zoomLabel->setText(QString::number(qRound(current * 100)) + QChar(u'%'));
        state_->zoomLabel->adjustSize();
        state_->zoomLabel->move((std::max)(0, state_->scroll->viewport()->width() - state_->zoomLabel->width() - 8), 8);
        state_->zoomLabel->show(); state_->zoomLabel->raise(); state_->zoomHide->start();
    });
    connect(state_->canvas, &EditorCanvas::outputRequested, this, [this](OutputIntent intent) { requestOutput(intent); });
    connect(state_->canvas, &EditorCanvas::closeRequested, this, &QWidget::close);
    connect(state_->canvas, &EditorCanvas::operationFailed, this, [this](EditorFailure failure) { showFailure(failure); });
    connect(state_->notes->list, &QListView::clicked, this, [this](const QModelIndex& index) {
        state_->canvas->selectAnnotation(index.data(::Qt::UserRole).toULongLong(), true);
    });
    connect(state_->notes->list->selectionModel(), &QItemSelectionModel::currentChanged, this,
        [this](const QModelIndex& current) {
            if (!state_->changingNote && current.isValid()) state_->canvas->selectAnnotation(current.data(::Qt::UserRole).toULongLong(), false);
        });
    connect(state_->notes->editor, &QPlainTextEdit::textChanged, this, [this] {
        if (!state_->changingNote && state_->selectedNote)
            state_->canvas->setAnnotationNote(state_->selectedNote, state_->notes->editor->toPlainText());
    });
    connect(state_->notes->remove, &QToolButton::clicked, this, [this] {
        QGuiApplication::inputMethod()->commit();
        state_->canvas->deleteAnnotation(state_->selectedNote);
    });
    connect(state_->notes->collapse, &QToolButton::clicked, this, [this] { state_->notesCollapsed = true; setNotesVisible(false); });
    refreshLanguage(); updateActions();
}

EditorWindow::~EditorWindow()
{
    state_->notes->editor->removeEventFilter(this);
    state_->notes->list->removeEventFilter(this);
    disconnect(state_->canvas, nullptr, this, nullptr);
    state_->canvas->cancelPointerGesture(); state_->canvas->finishTextEditing();
}
EditorCanvas* EditorWindow::canvas() const noexcept { return state_->canvas; }
bool EditorWindow::iconFontAvailable() const noexcept { return !state_->iconFamily.isEmpty(); }
bool EditorWindow::outputPending() const noexcept { return state_->pendingToken != 0; }
void EditorWindow::setCloseOnSuccessfulOutput(bool close) noexcept { state_->closeAfterOutput = close; }
bool EditorWindow::outputEnabled(OutputIntent intent) const noexcept
{ return index(intent) < state_->outputs.size() && state_->outputs[index(intent)]; }
void EditorWindow::setOutputEnabled(OutputIntent intent, bool enabled)
{
    if (index(intent) >= state_->outputs.size()) return;
    state_->outputs[index(intent)] = enabled; updateActions();
}

EditorFailure EditorWindow::loadImage(const QImage& image)
{
    auto result = state_->canvas->loadImage(image);
    if (!result) { fitToWorkArea(1); updateActions(); }
    return result;
}

bool EditorWindow::applyInitialPlacement(QScreen* target, QPoint imageTopLeft)
{
    if (QThread::currentThread() != thread() || !target || !QGuiApplication::screens().contains(target) || state_->initiallyPlaced ||
        !state_->canvas->hasImage() || state_->canvas->canUndo() || state_->canvas->canRedo() ||
        state_->canvas->pointerGestureActive() || state_->canvas->textEditing() || outputPending()) return false;
    const QPointer<EditorWindow> lifetime(this);
    const QPointer<QScreen> screenLifetime(target);
    state_->initiallyPlaced = true;
    setScreen(target);
    if (!lifetime || !screenLifetime) return false;
    // loadImage may have fitted on the primary monitor before its host knew the
    // capture source. Refit only this pristine document on the verified screen.
    fitToWorkArea(1);
    if (!lifetime || !screenLifetime) return false;
    if (!isVisible()) {
        state_->placementScreen = screenLifetime;
        state_->placementOrigin = imageTopLeft;
    }
    alignImageOrigin(*screenLifetime, imageTopLeft);
    return lifetime != nullptr;
}

void EditorWindow::alignImageOrigin(QScreen& target, QPoint imageTopLeft)
{
    state_->imageFrame->layout()->activate();
    if (layout()) layout()->activate();
    const auto area = target.availableGeometry();
    const auto offset = state_->canvas->mapTo(this, QPoint());
    const auto desired = imageTopLeft - offset;
    move(std::clamp(desired.x(), area.left(), (std::max)(area.left(), area.right() - width() + 1)),
        std::clamp(desired.y(), area.top(), (std::max)(area.top(), area.bottom() - height() + 1)));
}

void EditorWindow::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (std::exchange(state_->firstShow, false)) {
        syncDisplayGeometry();
        // The native surface can resolve a different DPR while it is mapped.
        scheduleDisplayGeometry();
    }
}

void EditorWindow::syncDisplayGeometry()
{
    // The fit follows the display scale. Manual zoom retains its scrollable
    // viewport and the anchor used by the canvas's normal zoom handling.
    if (qFuzzyCompare(state_->canvas->zoom(), state_->fittedZoom)) fitToWorkArea(state_->fitLimit);
    if (auto* target = state_->placementScreen.data(); target && target == screen())
        alignImageOrigin(*target, state_->placementOrigin);
}

void EditorWindow::scheduleDisplayGeometry()
{
    state_->displayGeometryPending = true;
    if (state_->displayGeometryScheduled) return;
    state_->displayGeometryScheduled = true;
    QTimer::singleShot(0, this, [this] {
        state_->displayGeometryScheduled = false;
        if (state_->canvas->pointerGestureActive()) return;
        state_->displayGeometryPending = false;
        if (isVisible()) {
            syncDisplayGeometry();
            state_->placementScreen.clear();
        }
    });
}

void EditorWindow::setTranslator(EditorTranslator translator)
{
    state_->translator = std::move(translator);
    state_->canvas->setTranslator(state_->translator);
    refreshLanguage();
}
QString EditorWindow::translated(QStringView key) const { return state_->translator ? state_->translator(key) : key.toString(); }

void EditorWindow::refreshLanguage()
{
    setWindowTitle(translated(u"cap.mark"));
    for (auto* button : findChildren<QToolButton*>()) {
        const auto key = button->property("languageKey").toString();
        if (key.isEmpty()) continue;
        const auto value = translated(key);
        button->setToolTip(value); button->setAccessibleName(value);
        if (button->icon().isNull()) button->setText(value);
    }
    state_->main->refreshTextWidths(); state_->style->refreshTextWidths();
    state_->notes->title->setText(translated(u"annotation.title"));
    state_->notes->collapse->setText(translated(u"annotation.collapse"));
    state_->notes->remove->setText(translated(u"annotation.remove"));
    state_->notes->editor->setPlaceholderText(translated(u"annotation.placeholder"));
    state_->notesModel->setEmptyText(translated(u"annotation.empty"));
    updateNoteAccessibleName();
}

void EditorWindow::makeMainToolbar()
{
    constexpr std::array<char16_t, 9> glyphs{u'\ue8e8', u'\ue6bc', u'\ue603', u'\ue776', 0, u'\ue601', u'\ue6ec', u'\ue82e', u'\ue6be'};
    for (std::size_t i = 0; i < editorTools.size(); ++i) {
        const auto tool = editorTools[i];
        auto* button = makeButton(state_->main, toolLanguageKey(tool), glyphs[i], state_->iconFamily, tool == EditorTool::Annotation);
        button->setCheckable(true); button->setProperty("tool", static_cast<int>(tool));
        state_->mainButtons.push_back(button); state_->main->add(button);
        connect(button, &QToolButton::clicked, this, [this, tool](bool checked) {
            state_->canvas->setTool(checked ? tool : EditorTool::None);
        });
    }
    state_->main->add(new ToolbarDivider(state_->main), static_cast<int>(UI::toolbarDivider));
    const auto action = [this](QString key, char16_t glyph) {
        auto* button = makeButton(state_->main, key, glyph, state_->iconFamily);
        state_->mainButtons.push_back(button); state_->main->add(button); return button;
    };
    state_->undo = action(QStringLiteral("tool.undo"), u'\ued85');
    state_->redo = action(QStringLiteral("tool.redo"), u'\ued8a');
    state_->main->add(new ToolbarDivider(state_->main), static_cast<int>(UI::toolbarDivider));
    state_->close = action(QStringLiteral("tool.close"), u'\ue62d');
    state_->save = action(QStringLiteral("tool.save"), u'\ue608');
    state_->clipboard = action(QStringLiteral("tool.clipboard"), u'\ue6ad');
    connect(state_->undo, &QToolButton::clicked, this, [this] {
        QGuiApplication::inputMethod()->commit();
        state_->canvas->undo();
    });
    connect(state_->redo, &QToolButton::clicked, this, [this] {
        QGuiApplication::inputMethod()->commit();
        state_->canvas->redo();
    });
    connect(state_->close, &QToolButton::clicked, this, &QWidget::close);
    connect(state_->save, &QToolButton::clicked, this, [this] { requestOutput(OutputIntent::SaveAs); });
    connect(state_->clipboard, &QToolButton::clicked, this, [this] { requestOutput(OutputIntent::Clipboard); });
}

void EditorWindow::rebuildStyleToolbar()
{
    state_->style->clear(); state_->toggles.clear(); state_->colors.clear(); state_->slider = nullptr;
    const auto tool = state_->canvas->tool();
    const auto* range = Editor::findToolSlider(toolId(tool));
    if (!range) { state_->style->hide(); return; }
    const auto toggle = [this, tool](QString key, char16_t glyph, const char* property) {
        auto* button = makeButton(state_->style, key, glyph, state_->iconFamily);
        button->setCheckable(true); button->setProperty("styleProperty", QByteArray(property));
        state_->toggles.push_back(button); state_->style->add(button);
        connect(button, &QToolButton::clicked, this, [this, tool, property](bool checked) {
            auto style = state_->canvas->toolStyle(tool);
            const QByteArray name(property);
            if (name == "filled") style.filled = checked;
            else if (name == "semiTransparent") style.semiTransparent = checked;
            else if (name == "bold") style.bold = checked;
            else if (name == "italic") style.italic = checked;
            else if (name == "rectangleMode") style.rectangleMode = checked;
            state_->canvas->setToolStyle(tool, style);
        });
    };
    switch (tool) {
    case EditorTool::Rectangle: toggle(QStringLiteral("tool.rectFill"), u'\ue602', "filled"); break;
    case EditorTool::Ellipse: toggle(QStringLiteral("tool.ellipseFill"), u'\ue600', "filled"); break;
    case EditorTool::Arrow: toggle(QStringLiteral("tool.arrowFill"), u'\ue604', "filled"); break;
    case EditorTool::Number: toggle(QStringLiteral("tool.numberFill"), u'\ue605', "filled"); break;
    case EditorTool::Line: toggle(QStringLiteral("tool.semiTransparent"), u'\ue607', "semiTransparent"); break;
    case EditorTool::Text:
        toggle(QStringLiteral("tool.bold"), u'\ue634', "bold"); toggle(QStringLiteral("tool.italic"), u'\ue682', "italic"); break;
    case EditorTool::Mosaic: case EditorTool::Eraser: toggle(QStringLiteral("tool.rectFill"), u'\ue602', "rectangleMode"); break;
    default: break;
    }
    auto* sliderBox = new QWidget(state_->style);
    auto* sliderLayout = new QHBoxLayout(sliderBox); sliderLayout->setContentsMargins(3, 0, 3, 0);
    state_->slider = new QSlider(::Qt::Horizontal, sliderBox); state_->slider->setObjectName(QStringLiteral("toolValue"));
    state_->slider->setFocusPolicy(::Qt::NoFocus); state_->slider->setRange(qRound(range->min), qRound(range->max));
    state_->slider->setSingleStep(1); state_->slider->setPageStep(1); sliderLayout->addWidget(state_->slider);
    state_->style->add(sliderBox, 106);
    connect(state_->slider, &QSlider::valueChanged, this, [this, tool](int value) {
        auto style = state_->canvas->toolStyle(tool); style.value = static_cast<float>(value);
        state_->canvas->setToolStyle(tool, style);
    });
    if (tool != EditorTool::Mosaic && tool != EditorTool::Eraser) {
        constexpr std::array<const char16_t*, 9> names{u"color.red",u"color.yellow",u"color.green",u"color.cyan",u"color.blue",u"color.purple",u"color.pink",u"color.black",u"color.white"};
        for (std::size_t i = 0; i < Editor::toolColors.size(); ++i) {
            auto* button = makeButton(state_->style, QString::fromUtf16(names[i]), 0, {});
            button->setIcon(QIcon(new EditorIcon(editorColor(Editor::toolColors[i]))));
            button->setToolButtonStyle(::Qt::ToolButtonIconOnly); button->setCheckable(true);
            state_->colors.push_back(button); state_->style->add(button);
            connect(button, &QToolButton::clicked, this, [this, tool, i] {
                auto style = state_->canvas->toolStyle(tool); style.rgba = Editor::toolColors[i];
                state_->canvas->setToolStyle(tool, style); updateStyleToolbar();
            });
        }
    }
    updateStyleToolbar(); refreshLanguage(); state_->style->setVisible(!state_->canvas->pureImageMode());
}

void EditorWindow::updateStyleToolbar()
{
    const auto style = state_->canvas->toolStyle(state_->canvas->tool());
    if (state_->slider) {
        const QSignalBlocker blocked(state_->slider); state_->slider->setValue(qRound(style.value));
        state_->slider->setToolTip(QString::number(style.value));
    }
    for (auto* button : state_->toggles) {
        const auto name = button->property("styleProperty").toByteArray();
        button->setChecked(name == "filled" ? style.filled : name == "semiTransparent" ? style.semiTransparent :
            name == "bold" ? style.bold : name == "italic" ? style.italic : style.rectangleMode);
    }
    for (std::size_t i = 0; i < state_->colors.size(); ++i) state_->colors[i]->setChecked(Editor::toolColors[i] == style.rgba);
}

void EditorWindow::updateActions()
{
    const bool active = !outputPending() && state_->canvas->hasImage();
    for (auto* button : state_->mainButtons) button->setEnabled(active);
    state_->close->setEnabled(true);
    state_->undo->setEnabled(active && state_->canvas->canUndo()); state_->redo->setEnabled(active && state_->canvas->canRedo());
    state_->save->setEnabled(active && outputEnabled(OutputIntent::SaveAs));
    state_->clipboard->setEnabled(active && outputEnabled(OutputIntent::Clipboard));
    state_->style->setEnabled(active); state_->notes->setEnabled(active);
}

void EditorWindow::syncAnnotations()
{
    if (state_->canvas->pointerGestureActive()) { state_->deferredNotes = true; return; }
    const auto notes = state_->canvas->document().annotationNotes();
    state_->changingNote = true; state_->notesModel->setNotes(notes); state_->changingNote = false;
    if (!state_->canvas->pureImageMode() && !state_->notesCollapsed && !notes.empty()) setNotesVisible(true);
    selectNote(state_->canvas->document().selectedAnnotation(), false);
}

void EditorWindow::updateNoteAccessibleName()
{
    const auto suffix = state_->selectedNote ? QStringLiteral(" #") + QString::number(state_->selectedNote) : QString();
    state_->notes->editor->setAccessibleName(translated(u"annotation.edit") + suffix);
    state_->notes->remove->setAccessibleName(translated(u"annotation.remove") + suffix);
}

void EditorWindow::selectNote(quint64 number, bool focus)
{
    const auto* shape = state_->canvas->document().findAnnotation(number);
    if (!shape) number = 0;
    const bool changed = number != state_->selectedNote;
    auto* list = state_->notes->list;
    auto* editor = state_->notes->editor;
    const bool wasEditing = editor->hasFocus();
    if (changed && wasEditing) QGuiApplication::inputMethod()->commit();
    state_->selectedNote = number;
    state_->changingNote = true;
    const auto modelIndex = state_->notesModel->find(number);
    list->setCurrentIndex(modelIndex);
    if (modelIndex.isValid() && (focus || changed)) list->scrollTo(modelIndex, QAbstractItemView::EnsureVisible);
    if (changed) {
        editor->setPlainText(shape ? QString::fromStdWString(shape->annotationModel()->note()) : QString());
        editor->moveCursor(QTextCursor::End);
    }
    list->setEditingRow(modelIndex);
    state_->changingNote = false;
    state_->notes->remove->setEnabled(number != 0);
    updateNoteAccessibleName();
    if (focus && modelIndex.isValid()) editor->setFocus(::Qt::OtherFocusReason);
    if (!modelIndex.isValid() && wasEditing) list->setFocus(::Qt::OtherFocusReason);
}

void EditorWindow::setNotesVisible(bool visible)
{
    if (state_->canvas->pointerGestureActive()) { state_->deferredNotesVisibility = visible; return; }
    if (visible == !state_->notes->isHidden()) return;
    if (!visible) QGuiApplication::inputMethod()->commit();
    state_->notes->setVisible(visible); state_->canvas->setAnnotationPanelVisible(visible);
    if (!visible && state_->canvas->tool() == EditorTool::Annotation) state_->canvas->setTool(EditorTool::None);
    if (!state_->canvas->pureImageMode()) fitToWorkArea(state_->canvas->zoom());
}

void EditorWindow::fitToWorkArea(qreal maximumZoom)
{
    if (!state_->canvas->hasImage()) return;
    const auto available = screen()->availableGeometry().size();
    const bool includeNotes = !state_->notes->isHidden();
    int panelExtent = 0;
    if (includeNotes) {
        const int desired = std::clamp(qRound(available.width() * .36), 240, 340);
        state_->notes->setFixedWidth((std::min)(desired, (std::max)(160, available.width() - 80)));
        panelExtent = state_->notes->width() + notePanelSpacing;
    }
    const int frameAndPanel = imageFrameExtra.width() + panelExtent;
    const int widthLimit = (std::max)(1, available.width() - frameAndPanel);
    const auto source = state_->canvas->originalImage().size();
    const auto dpr = state_->canvas->devicePixelRatioF();
    // Choose a width first so wrapped toolbars get their actual vertical space.
    const auto widthFit = (std::min)({maximumZoom, widthLimit * dpr / source.width(),
        (std::max)(1, available.height() - imageFrameExtra.height()) * dpr / source.height()});
    const int minimumWidth = state_->canvas->pureImageMode() ? 1 : 320;
    const int width = std::clamp(qCeil(source.width() * widthFit / dpr) + frameAndPanel,
        (std::min)(minimumWidth, available.width()), available.width());
    int chrome = 0;
    for (auto* toolbar : {state_->main, state_->style}) {
        if (!toolbar->isHidden()) chrome += toolbar->heightForWidth(width) + editorSpacing;
    }
    if (!state_->status->isHidden()) chrome += state_->status->heightForWidth(width) + editorSpacing;
    const int heightLimit = (std::max)(1, available.height() - chrome - imageFrameExtra.height());
    const auto heightFit = heightLimit * dpr / source.height();
    state_->canvas->setZoom((std::min)(widthFit, heightFit));
    state_->fitLimit = maximumZoom;
    state_->fittedZoom = state_->canvas->zoom();
    const int frameHeight = state_->canvas->sizeHint().height() + imageFrameExtra.height();
    const int contentHeight = includeNotes ? (std::max)(frameHeight, state_->notes->minimumHeight()) : frameHeight;
    const QSize extent(width, (std::min)(available.height(), contentHeight + chrome));
    resize(extent);
    state_->imageFrame->layout()->activate();
    layout()->activate();
    // Resizing can reduce the toolbar's current wrapped minimum height,
    // especially when the editing toolbar reappears after a small pure pin.
    if (size() != extent) resize(extent);
}

void EditorWindow::showFailure(EditorFailure failure, const QString& message)
{
    state_->status->setStyleSheet(QStringLiteral("color: #a61d24; background: #fff1f0;"));
    state_->status->setText(message.isEmpty() ? translated(u"annotation.exportFailed") : message);
    state_->status->show(); emit operationFailed(failure);
}

void EditorWindow::setBusy(bool busy)
{
    state_->canvas->setInteractionEnabled(!busy); updateActions(); emit outputPendingChanged(busy);
}

bool EditorWindow::requestOutput(OutputIntent intent)
{
    if (outputPending() || !outputEnabled(intent) || !state_->canvas->hasImage() || state_->canvas->pointerGestureActive()) return false;
    if (state_->nextToken == 0) { showFailure({EditorFailure::Code::InvalidOperation}); return false; }
    QGuiApplication::inputMethod()->commit();
    state_->previousFocus = QApplication::focusWidget();
    std::shared_ptr<EditorCanvas::ExportSnapshot> snapshot;
    try { snapshot = std::make_shared<EditorCanvas::ExportSnapshot>(); }
    catch (const std::bad_alloc&) { showFailure({EditorFailure::Code::OutOfMemory}); return false; }
    const auto error = state_->canvas->snapshotExport(*snapshot);
    if (error) { showFailure(error); return false; }
    state_->pendingToken = state_->nextToken++;
    state_->pendingIntent = intent;
    state_->status->hide();
    const auto token = state_->pendingToken;
    const QPointer<EditorWindow> lifetime(this);
    setBusy(true);
    if (!lifetime) return true;
    // Short operations never flash a busy cursor or a transient progress label.
    // A stale token cannot overwrite a newer receipt or failure.
    if (intent == OutputIntent::Clipboard) QTimer::singleShot(150, this, [this, token] {
        if (state_->pendingToken != token) return;
        state_->status->setStyleSheet(QStringLiteral("color: #334155; background: #f1f5f9;"));
        state_->status->setText(translated(u"capture.preparing"));
        state_->status->show();
    });
    emit outputRequested(token, intent, std::move(snapshot));
    return true;
}

void EditorWindow::completeOutput(quint64 token, OutputResult result, const QString& message)
{
    if (!token || token != state_->pendingToken) return;
    const auto intent = state_->pendingIntent;
    const auto focus = state_->previousFocus;
    const bool close = result == OutputResult::Succeeded && state_->closeAfterOutput;
    state_->pendingToken = 0;
    state_->status->hide();
    const QPointer<EditorWindow> lifetime(this);
    setBusy(false);
    if (!lifetime) return;
    if (result == OutputResult::Failed) {
        const auto fallback = intent == OutputIntent::Clipboard ? translated(u"clipboard.copyFailed") : translated(u"clipboard.saveFailed");
        showFailure({EditorFailure::Code::InvalidOperation}, message.isEmpty() ? fallback : message);
        if (!lifetime) return;
    }
    if (focus && !close) focus->setFocus(::Qt::OtherFocusReason);
    emit outputFinished(intent, result);
    if (lifetime && close) this->close();
}

bool EditorWindow::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == state_->notes->editor || watched == state_->notes->list) && event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->modifiers().testFlag(::Qt::ControlModifier) && key->key() == ::Qt::Key_S) {
            requestOutput(OutputIntent::SaveAs); return true;
        }
        if (watched == state_->notes->list) {
            if (key->key() == ::Qt::Key_Delete || key->key() == ::Qt::Key_Backspace) {
                if (!key->isAutoRepeat()) state_->canvas->deleteAnnotation(state_->selectedNote);
                return true;
            }
            if (key->key() == ::Qt::Key_Return || key->key() == ::Qt::Key_Enter || key->key() == ::Qt::Key_F2) {
                selectNote(state_->selectedNote, true); return true;
            }
        } else if (key->key() == ::Qt::Key_Escape) {
            QGuiApplication::inputMethod()->commit();
            state_->canvas->setFocus(::Qt::OtherFocusReason); return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void EditorWindow::closeEvent(QCloseEvent* event)
{
    if (outputPending()) { event->ignore(); emit outputCancellationRequested(state_->pendingToken); return; }
    state_->canvas->cancelPointerGesture(); state_->canvas->finishTextEditing();
    QGuiApplication::inputMethod()->commit();
    event->accept();
}
bool EditorWindow::event(QEvent* event)
{
    // QWidget dispatches WindowDeactivate through event(), not changeEvent().
    // End a pin move/draw immediately even when the focused child stays the same.
    if (event->type() == QEvent::WindowDeactivate && state_ && state_->canvas) {
        const QPointer<EditorWindow> lifetime(this);
        state_->canvas->cancelPointerGesture();
        if (!lifetime) return true;
    }
    return QWidget::event(event);
}
void EditorWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) refreshLanguage();
    QWidget::changeEvent(event);
}

} // namespace HuhuCapture::UI::Qt
