#include "NoteWidget.h"
#include "Database.h"

#include <QTextEdit>
#include <QVBoxLayout>
#include <QTimer>
#include <QMouseEvent>
#include <QEvent>
#include <QWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QMenu>
#include <QContextMenuEvent>
#include <QLabel>
#include <QResizeEvent>
#include <QLineEdit>

NoteWidget::NoteWidget(int id)
    : m_id(id)
{
    setWindowFlags(
        Qt::Window |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint
    );

    setWindowTitle("Post-it");

    auto *layout = new QVBoxLayout(this);

    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    // Title bar for moving the note
    handle = new QWidget(this);
    handle->setObjectName("handle");
    handle->setFixedHeight(24);

    auto *handleLayout = new QHBoxLayout(handle);
    handleLayout->setContentsMargins(4, 0, 4, 0);

    auto *closeButton = new QPushButton("×");
    closeButton->setFixedSize(20, 20);

    // Title area
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText("Title");
    titleEdit->setFrame(false);
    titleEdit->setReadOnly(true);
    titleEdit->installEventFilter(this);

    handleLayout->addWidget(titleEdit, 1);
    handleLayout->addWidget(closeButton, 0);

    handle->installEventFilter(this);

    // Text area
    editor = new QTextEdit(this);

    editor->installEventFilter(this);

    cornerSpacer = new QLabel(editor);
    editor->setCornerWidget(cornerSpacer);
    cornerSpacer->setFixedSize(18,18);

    resizeHandle = new QLabel("◢", this);
    resizeHandle->setFixedSize(18,18);
    resizeHandle->setAlignment(Qt::AlignCenter);

    resizeHandle->setStyleSheet(R"(
        QLabel {
            background: transparent;
            color: gray;
            font-size: 14px;
        }
    )");

    resizeHandle->show();
    resizeHandle->raise();
    resizeHandle->installEventFilter(this);

    layout->addWidget(handle);
    layout->addWidget(editor);

    setColor("#FFF59D");

    connect(closeButton,
        &QPushButton::clicked,
        this,
        &NoteWidget::deleteNote);

    connect(titleEdit,
        &QLineEdit::editingFinished,
        this,
        &NoteWidget::save);

    connect(titleEdit,
        &QLineEdit::editingFinished,
        this,
        [this]()
        {
            editingTitle = false;
            titleEdit->setReadOnly(true);
            save();
        });

    auto *timer = new QTimer(this);

    connect(timer,
            &QTimer::timeout,
            this,
            &NoteWidget::save);

    timer->start(3000);
}

void NoteWidget::save()
{
    NoteData n;

    n.id = m_id;
    n.title = titleEdit->text();
    n.text = editor->toPlainText();

    n.x = x();
    n.y = y();

    n.width = width();
    n.height = height();
    n.color = currentColor;

    Database::instance().saveNote(n);
}

void NoteWidget::closeEvent(QCloseEvent *event)
{
    save();
    QWidget::closeEvent(event);
}

bool NoteWidget::eventFilter(QObject *obj, QEvent *event)
{
    //
    // TITLE
    //
    if (obj == titleEdit)
    {
        switch (event->type())
        {
        case QEvent::MouseButtonDblClick:
        {
            editingTitle = true;

            titleEdit->setReadOnly(false);
            titleEdit->setFocus();
            titleEdit->selectAll();

            return true;
        }

        case QEvent::FocusOut:
        {
            if (editingTitle)
            {
                editingTitle = false;
                titleEdit->setReadOnly(true);
                save();
            }

            break;
        }

        default:
            break;
        }
    }

    //
    // MOVE
    //
    if ((obj == handle) ||
        (obj == titleEdit && titleEdit->isReadOnly()))
    {
        switch (event->type())
        {
            case QEvent::MouseButtonPress:
            {
                auto *e =
                    static_cast<QMouseEvent*>(event);

                if (e->button() == Qt::LeftButton)
                {
                    dragging = true;

                    dragPosition =
                        e->globalPosition().toPoint()
                        - frameGeometry().topLeft();
                }

                return true;
            }

            case QEvent::MouseMove:
            {
                if (!dragging)
                    return true;

                auto *e =
                    static_cast<QMouseEvent*>(event);

                move(
                    e->globalPosition().toPoint()
                    - dragPosition
                );

                return true;
            }

            case QEvent::MouseButtonRelease:
            {
                dragging = false;
                save();
                return true;
            }

            default:
                break;
        }
    }

    //
    // RESIZE
    //
    if (obj == resizeHandle)
    {
        switch (event->type())
        {
            case QEvent::MouseButtonPress:
            {
                auto *e =
                    static_cast<QMouseEvent*>(event);

                if (e->button() == Qt::LeftButton)
                {
                    resizing = true;

                    resizeStartPos =
                        e->globalPosition().toPoint();

                    resizeStartSize = size();
                }

                return true;
            }

            case QEvent::MouseMove:
            {
                if (!resizing)
                    return true;

                auto *e =
                    static_cast<QMouseEvent*>(event);

                QPoint delta =
                    e->globalPosition().toPoint()
                    - resizeStartPos;

                resize(
                    qMax(150,
                         resizeStartSize.width()
                         + delta.x()),
                    qMax(100,
                         resizeStartSize.height()
                         + delta.y())
                );

                return true;
            }

            case QEvent::MouseButtonRelease:
            {
                resizing = false;
                save();
                return true;
            }

            default:
                break;
        }
    }

    return QWidget::eventFilter(obj, event);
}

void NoteWidget::setText(const QString& text)
{
    editor->setPlainText(text);
}

void NoteWidget::deleteNote()
{
    auto reply =
        QMessageBox::question(
            this,
            "Delete",
            "Delete this note?"
        );

    if (reply != QMessageBox::Yes)
        return;

    Database::instance().deleteNote(m_id);

    close();
}

void NoteWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);

    QAction *remove =
        menu.addAction("Delete note");

    auto *colorMenu =
        menu.addMenu("Color");

    QAction *yellow =
        colorMenu->addAction("Yellow");

    QAction *green =
        colorMenu->addAction("Green");

    QAction *blue =
        colorMenu->addAction("Blue");

    QAction *pink =
        colorMenu->addAction("Pink");

    QAction *selected =
        menu.exec(event->globalPos());

    if (selected == remove)
    {
        deleteNote();
    }
    else if (selected == yellow)
    {
        setColor("#FFF59D");
        save();
    }
    else if (selected == green)
    {
        setColor("#A5D6A7");
        save();
    }
    else if (selected == blue)
    {
        setColor("#90CAF9");
        save();
    }
    else if (selected == pink)
    {
        setColor("#F8BBD0");
        save();
    }
    else if (selected == remove)
    {
        deleteNote();
    }
}

void NoteWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    if (resizeHandle)
    {
        resizeHandle->move(
            width() - resizeHandle->width(),
            height() - resizeHandle->height()
        );
    }
}

void NoteWidget::setColor(const QString& color)
{
    currentColor = color;

    QColor noteColor(color);

    QColor handleColor =
        noteColor.darker(115);

    QColor borderColor =
        noteColor.darker(140);

    setStyleSheet(QString(R"(
        QWidget {
            background: %1;
        }

        #handle {
            background: %2;
            border-bottom: 1px solid %3;
        }

        QTextEdit {
            background: %1;
            border: none;
            padding: 4px;
        }

        QPushButton {
            border: none;
            background: transparent;
            font-weight: bold;
        }

        QPushButton:hover {
            background: rgba(255,0,0,50);
        }

        QLineEdit {
            background: transparent;
            border: none;
            padding-left: 4px;
            font-weight: bold;
        }
    )")
        .arg(noteColor.name())
        .arg(handleColor.name())
        .arg(borderColor.name()));

    resizeHandle->setStyleSheet(
        QString(
            "background: transparent;"
            "color: %1;"
            "font-size: 14px;")
            .arg(borderColor.name()));
}

void NoteWidget::setTitle(
    const QString& title)
{
    titleEdit->setText(title);
}
