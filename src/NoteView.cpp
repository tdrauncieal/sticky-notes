#include "NoteView.h"

#include <QLineEdit>
#include <QTextEdit>
#include <QColor>
#include <QMessageBox>
#include <QBoxLayout>

NoteView::NoteView(NoteModel& source, QWidget *parent)
    : QWidget(parent)
    , model(source)
    , titleEdit(nullptr)
    , editor(nullptr)
{
    auto *layout = new QVBoxLayout(this);

    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    handle = new QWidget(this);
    handle->setObjectName("handle");
    handle->setFixedHeight(24);

    handleLayout = new QHBoxLayout(handle);
    handleLayout->setContentsMargins(4, 0, 4, 0);

    titleEdit = new QLineEdit(this);

    titleEdit->setPlaceholderText(tr("Title"));
    titleEdit->setFrame(false);
    titleEdit->setReadOnly(true);

    handleLayout->addWidget(titleEdit, 1);

    editor = new QTextEdit(this);

    layout->addWidget(handle);
    layout->addWidget(editor);

    titleEdit->setText(data().title);
    updateColorTheme();
    connect(&model, &NoteModel::colorChanged, this, &NoteView::updateColorTheme);
}

QColor NoteView::noteColor() const
{
    return QColor(data().color);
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

void NoteView::deleteNote()
{
    if (QMessageBox::question(this, tr("Delete"), tr("Delete this note?")) != QMessageBox::Yes)
        return;

    if (!model.remove()) {
        QMessageBox::warning(this, tr("Delete"), tr("Could not delete the note."));
        return;
    }
    emit noteDeleted(id());
}
