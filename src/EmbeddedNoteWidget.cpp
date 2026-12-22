#include "EmbeddedNoteWidget.h"

#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QHBoxLayout>

EmbeddedNoteWidget::EmbeddedNoteWidget(
    NoteModel& source,
    QWidget *parent)
    : NoteView(source, parent)
{
    auto *deleteButton =
        new QPushButton("🗑");

    deleteButton->setFixedSize(20, 20);
    deleteButton->setToolTip("Delete note");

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
    connect(&model, &NoteModel::contentChanged, this, &EmbeddedNoteWidget::updatePreview);
    updatePreview();
    updateFavoriteIcon();

    connect(deleteButton,
            &QPushButton::clicked,
            this,
            &NoteView::deleteNote);

    titleEdit->setReadOnly(true);
    titleEdit->setAttribute(Qt::WA_TransparentForMouseEvents);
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
    editor->setPlainText(end < 0 ? text : text.left(end) + "\n...");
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
