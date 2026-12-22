#include "NoteView.h"
#include "Database.h"

#include <QLineEdit>
#include <QTextEdit>
#include <QColor>
#include <QMessageBox>
#include <QTimer>
#include <QBoxLayout>

NoteView::NoteView(int id, QWidget *parent)
    : QWidget(parent)
    , m_id(id)
    , titleEdit(nullptr)
    , editor(nullptr)
    , currentColor("#FFF59D")
{
    lastSavedTitle.clear();
    lastSavedText.clear();
    lastSavedColor = currentColor;
    lastSaveFavorite = favorite;

    auto *layout = new QVBoxLayout(this);

    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    handle = new QWidget(this);
    handle->setObjectName("handle");
    handle->setFixedHeight(24);

    handleLayout = new QHBoxLayout(handle);
    handleLayout->setContentsMargins(4, 0, 4, 0);

    titleEdit = new QLineEdit(this);

    titleEdit->setPlaceholderText("Title");
    titleEdit->setFrame(false);
    titleEdit->setReadOnly(true);

    handleLayout->addWidget(titleEdit, 1);

    editor = new QTextEdit(this);

    layout->addWidget(handle);
    layout->addWidget(editor);

    setColor("#FFF59D");

    connect(titleEdit,
        &QLineEdit::editingFinished,
        this,
        &NoteView::save);

    connect(titleEdit,
        &QLineEdit::editingFinished,
        this,
        [this]()
        {
            editingTitle = false;
            titleEdit->setReadOnly(true);
            NoteView::save();
        });

    connect(titleEdit,
            &QLineEdit::textChanged,
            this,
            [this]()
            {
                emit contentUpdated(m_id);
            });

    connect(editor,
            &QTextEdit::textChanged,
            this,
            [this]()
            {
                emit contentUpdated(m_id);
            });

    auto *timer = new QTimer(this);

    connect(timer,
            &QTimer::timeout,
            this,
            &NoteView::save);

    timer->start(3000);
}

int NoteView::id() const
{
    return m_id;
}

QString NoteView::title() const
{
    return titleEdit
        ? titleEdit->text()
        : QString();
}

QString NoteView::text() const
{
    return editor
        ? editor->toPlainText()
        : QString();
}

QString NoteView::color() const
{
    return currentColor;
}

QString NoteView::previewText(int maxLen) const
{
    QString txt = text();

    txt.replace('\n', ' ');

    if (txt.length() > maxLen)
        txt = txt.left(maxLen) + "...";

    return txt;
}

void NoteView::setTitle(const QString& title)
{
    if (titleEdit)
        titleEdit->setText(title);
}

void NoteView::setText(const QString& text)
{
    if (editor)
        editor->setPlainText(text);
}

void NoteView::setColor(const QString& color)
{
    currentColor = color;
    updateColorTheme();
}

QColor NoteView::noteColor() const
{
    return QColor(currentColor);
}

QColor NoteView::handleColor() const
{
    return noteColor().darker(115);
}

QColor NoteView::borderColor() const
{
    return noteColor().darker(140);
}

void NoteView::updateColorTheme()
{
    setStyleSheet(QString(R"(
        QWidget {
            background: %1;
        }

        #handle {
            background: %2;
            border-top-left-radius: 8px;
            border-top-right-radius: 8px;
            border-bottom: 1px solid %3;
        }

        QTextEdit {
            background: %1;
            border: none;
            padding: 4px;
            border-bottom-left-radius: 8px;
            border-bottom-right-radius: 8px;
        }

        QLineEdit {
            background: transparent;
            border: none;
            padding-left: 4px;
            font-weight: bold;
        }

        QPushButton {
            border: none;
            background: transparent;
            font-weight: bold;
        }

        QPushButton:hover {
            background: rgba(255,0,0,50);
        }
    )")
        .arg(noteColor().name())
        .arg(handleColor().name())
        .arg(borderColor().name()));
}

void NoteView::save()
{
    if (!editor || !titleEdit)
        return;

    QString title = titleEdit->text();
    QString text = editor->toPlainText();

    if (title == lastSavedTitle &&
        text == lastSavedText &&
        currentColor == lastSavedColor &&
        favorite == lastSaveFavorite)
    {
        return;
    }

    NoteData n;

    n.id = m_id;
    n.title = titleEdit->text();
    n.text = editor->toPlainText();
    n.color = currentColor;
    n.favorite = favorite;

    Database::instance().saveContent(n);

    lastSavedTitle = title;
    lastSavedText = text;
    lastSavedColor = currentColor;
    lastSaveFavorite = favorite;

    emit noteChanged();
}

void NoteView::deleteNote()
{
    // if (editor->toPlainText().isEmpty() /*&&
    //     !titleEdit->text().isEmpty()*/)
    // {
        auto reply =
            QMessageBox::question(
                this,
                "Delete",
                "Delete this note?");

        if (reply != QMessageBox::Yes)
            return;
    // }

    Database::instance().deleteNote(m_id);

    emit noteDeleted(m_id);
}

bool NoteView::isFavorite() const
{
    return favorite;
}

void NoteView::setFavorite(bool value)
{
    if (favorite == value)
        return;

    favorite = value;
    emit favoriteChanged(m_id, value);
}
