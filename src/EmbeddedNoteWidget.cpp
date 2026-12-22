#include "EmbeddedNoteWidget.h"

#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QHBoxLayout>

EmbeddedNoteWidget::EmbeddedNoteWidget(
    int id,
    QWidget *parent)
    : NoteView(id, parent)
{
    // auto *deleteButton =
    //     new QPushButton(this);
    auto *deleteButton =
        new QPushButton("🗑");

    deleteButton->setFixedSize(20, 20);
    deleteButton->setToolTip("Delete note");
    // deleteButton->setIcon(
    //     style()->standardIcon(
    //         QStyle::SP_TrashIcon));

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
            setFavorite(!isFavorite());
        });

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

void EmbeddedNoteWidget::save()
{
    // Embedded previews must not write to the database.
}

void EmbeddedNoteWidget::setText(
    const QString& text)
{
    auto makePreview =
    [](const QString& text)
    {
        QStringList lines =
            text.split(
                '\n',
                Qt::KeepEmptyParts);

        if (lines.size() <= PREVIEW_LINES)
            return text;

        QStringList preview =
            lines.mid(0, PREVIEW_LINES);

        return preview.join("\n")
               + "\n...";
    };

    NoteView::setText(makePreview(text));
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
        isFavorite()
            ? "★"
            : "☆");
}

void EmbeddedNoteWidget::setFavorite(bool value)
{
    updateFavoriteIcon();
    NoteView::setFavorite(value);
}