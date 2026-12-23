#include "EmbeddedNoteWidget.h"
#include "Markdown.h"
#include "NoteGroupManager.h"

#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QPainter>
#include <QMenu>
#include <QContextMenuEvent>
#include <QMouseEvent>

EmbeddedNoteWidget::EmbeddedNoteWidget(
    NoteModel& source,
    QWidget *parent, NoteGroupManager* manager)
    : NoteView(source, parent), groups(manager)
{
    groupButton = new QPushButton(handle);
    groupButton->setObjectName("panelGroupButton");
    groupButton->setFixedHeight(20);
    groupButton->hide();
    handleLayout->insertWidget(0, groupButton);
    connect(groupButton, &QPushButton::clicked, this, [this] {
        expanded = !expanded;
        emit expansionChanged();
    });

    auto *deleteButton =
        new QPushButton("🗑");

    deleteButton->setFixedSize(20, 20);
    deleteButton->setToolTip(tr("Delete note"));

    favoriteButton =
        new QPushButton("☆");

    favoriteButton->setFixedSize(20, 20);

    handleLayout->addWidget(favoriteButton, 0);
    handleLayout->addWidget(deleteButton, 0);

    connect(
        favoriteButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            model.setFavorite(!data().favorite);
        });

    connect(&model, &NoteModel::favoriteChanged, this, &EmbeddedNoteWidget::updateFavoriteIcon);
    if (groups)
        connect(groups, &NoteGroupManager::targetsChanged, this, [this] {
            if (data().text.contains("[[") || data().text.contains("note://"))
                updatePreview();
        });
    connect(&model, &NoteModel::contentChanged, this, &EmbeddedNoteWidget::updatePreview);
    updatePreview();
    updateFavoriteIcon();

    connect(deleteButton,
            &QPushButton::clicked,
            this,
            &NoteView::deleteNote);

    titleEdit->setReadOnly(true);
    titleEdit->setAttribute(Qt::WA_TransparentForMouseEvents);
    setMouseTracking(true);
    editor->setReadOnly(true);
    editor->setAttribute(Qt::WA_TransparentForMouseEvents);

    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    editor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QFontMetrics fm(editor->font());
    editor->setFixedHeight(fm.lineSpacing() * (PREVIEW_LINES + 1) + 8);

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto f = editor->font();
    f.setPointSize(qMax( 7.0, f.pointSize() * 0.85));
    editor->setFont(f);
    titleEdit->setFont(f);
}

void EmbeddedNoteWidget::setGroupInfo(int count, int matches, bool searching)
{
    groupButton->setVisible(count > 0);
    if (!count) {
        expanded = true;
        return;
    }
    const bool open = searching ? matches > 0 : expanded;
    const QString label = searching && matches != count
        ? QString("%1/%2").arg(matches).arg(count) : QString::number(count);
    groupButton->setText((open ? QString("▾ ") : QString("▸ ")) + label);
    groupButton->setFixedWidth(groupButton->fontMetrics().horizontalAdvance(groupButton->text()) + 10);
    groupButton->setEnabled(!searching);
    const QString action = searching ? tr("Subnotes matching the search")
        : open ? tr("Collapse subnotes in the panel") : tr("Expand subnotes in the panel");
    groupButton->setAccessibleName(action + " (" + label + ")");
    groupButton->setToolTip(action);
}

void EmbeddedNoteWidget::setBranch(bool last)
{
    lastChild = last;
    layout()->setContentsMargins(data().parentId ? 24 : 0, 0, 0, 0);
    update();
}

void EmbeddedNoteWidget::paintEvent(QPaintEvent* event)
{
    NoteView::paintEvent(event);
    if (!data().parentId)
        return;

    QPainter painter(this);
    painter.fillRect(0, 0, 24, height(), parentWidget()->palette().window());
    painter.setPen(QPen(parentWidget()->palette().mid().color(), 2));
    const int y = handle->height() / 2;
    painter.drawLine(10, 0, 10, lastChild ? y : height());
    painter.drawLine(10, y, 21, y);
}

void EmbeddedNoteWidget::updatePreview()
{
    titleEdit->setText(data().title);
    const auto& text = data().text;
    int end = -1;
    for (int line = 0; line < PREVIEW_LINES; ++line) {
        end = text.indexOf('\n', end + 1);
        if (end < 0)
            break;
    }
    Markdown::render(editor->document(), Markdown::parse(end < 0 ? text : text.left(end) + "\n..."), groups);
}

void EmbeddedNoteWidget::mouseMoveEvent(QMouseEvent* event)
{
    const auto point = editor->viewport()->mapFrom(this, event->pos());
    const auto url = editor->anchorAt(point);
    setToolTip(LinkHandler::tooltip(url, groups));
    setCursor(!url.isEmpty() || Markdown::taskAt(editor, point, true) >= 0
              ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void EmbeddedNoteWidget::contextMenuEvent(QContextMenuEvent* event)
{
    const auto url = editor->anchorAt(editor->viewport()->mapFrom(this, event->pos()));
    if (url.isEmpty()) {
        NoteView::contextMenuEvent(event);
        return;
    }
    QMenu menu(this);
    LinkHandler::addActions(&menu, this, url, groups);
    menu.exec(event->globalPos());
}

void EmbeddedNoteWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        const auto point = editor->viewport()->mapFrom(this, event->pos());
        const auto url = editor->anchorAt(point);
        if (!url.isEmpty()) {
            LinkHandler::open(this, url, groups);
            event->accept();
            return;
        }
        const int task = Markdown::taskAt(editor, point, true);
        if (task >= 0) {
            emit taskClicked(task);
            event->accept();
            return;
        }
    }
    NoteView::mousePressEvent(event);
}

void EmbeddedNoteWidget::mouseDoubleClickEvent(
    QMouseEvent *event)
{
    emit activated(id());

    NoteView::mouseDoubleClickEvent(event);
}

void EmbeddedNoteWidget::updateFavoriteIcon()
{
    favoriteButton->setText(
        data().favorite
            ? "★"
            : "☆");
}
