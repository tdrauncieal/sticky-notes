#include "NoteWidget.h"
#include "Database.h"

#include <QTextEdit>
#include <QVBoxLayout>
#include <QMouseEvent>
#include <QEvent>
#include <QWidget>
#include <QPushButton>
#include <QMenu>
#include <QContextMenuEvent>
#include <QLabel>
#include <QResizeEvent>
#include <QLineEdit>

NoteWidget::NoteWidget(int id)
    : NoteView(id)
{
    setWindowFlags(
        Qt::Window |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint
    );

    setWindowTitle("Post-it");

    auto *closeButton = new QPushButton("×");
    closeButton->setFixedSize(20, 20);

    handleLayout->addWidget(closeButton, 0);

    titleEdit->installEventFilter(this);
    handle->installEventFilter(this);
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

    connect(closeButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            save();
            saveGeometry();
            hide();
        });
}

void NoteWidget::closeEvent(QCloseEvent *event)
{
    save();
    saveGeometry();
    QWidget::closeEvent(event);
}

bool NoteWidget::eventFilter(
    QObject *obj,
    QEvent *event)
{
    if (obj == titleEdit)
    {
        if (handleTitleEvent(event))
            return true;
    }

    if (obj == handle ||
        (obj == titleEdit &&
         titleEdit->isReadOnly()))
    {
        if (handleDragEvent(event))
            return true;
    }

    if (obj == resizeHandle)
    {
        if (handleResizeEvent(event))
            return true;
    }

    return QWidget::eventFilter(
        obj,
        event);
}

bool NoteWidget::handleTitleEvent(
    QEvent *event)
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

                titleEdit->setReadOnly(
                    true);

                save();
            }

            return false;
        }

        case QEvent::ContextMenu:
        {
            auto *e =
                static_cast<QContextMenuEvent*>(
                    event);

            contextMenuEvent(e);

            return true;
        }

        default:
            return false;
    }
}

bool NoteWidget::handleDragEvent(
    QEvent *event)
{
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        {
            auto *e =
                static_cast<QMouseEvent*>(
                    event);

            if (e->button() !=
                Qt::LeftButton)
            {
                return false;
            }

            dragging = true;

            dragPosition =
                e->globalPosition()
                    .toPoint()
                - frameGeometry()
                    .topLeft();

            return true;
        }

        case QEvent::MouseMove:
        {
            if (!dragging)
                return true;

            auto *e =
                static_cast<QMouseEvent*>(
                    event);

            move(
                e->globalPosition()
                    .toPoint()
                - dragPosition);

            return true;
        }

        case QEvent::MouseButtonRelease:
        {
            dragging = false;

            saveGeometry();

            return true;
        }

        default:
            return false;
    }
}

bool NoteWidget::handleResizeEvent(
    QEvent *event)
{
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        {
            auto *e =
                static_cast<QMouseEvent*>(
                    event);

            if (e->button() !=
                Qt::LeftButton)
            {
                return false;
            }

            resizing = true;

            resizeStartPos =
                e->globalPosition()
                    .toPoint();

            resizeStartSize =
                size();

            return true;
        }

        case QEvent::MouseMove:
        {
            if (!resizing)
                return true;

            auto *e =
                static_cast<QMouseEvent*>(
                    event);

            QPoint delta =
                e->globalPosition()
                    .toPoint()
                - resizeStartPos;

            resize(
                qMax(
                    150,
                    resizeStartSize.width()
                    + delta.x()),
                qMax(
                    100,
                    resizeStartSize.height()
                    + delta.y()));

            return true;
        }

        case QEvent::MouseButtonRelease:
        {
            resizing = false;

            saveGeometry();

            return true;
        }

        default:
            return false;
    }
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

void NoteWidget::updateColorTheme()
{
    NoteView::updateColorTheme();

    resizeHandle->setStyleSheet(
        QString(
            "background: transparent;"
            "color: %1;"
            "font-size: 14px;")
            .arg(borderColor().name()));
}

void NoteWidget::saveGeometry()
{
    NoteData n;

    n.id = m_id;

    n.x = x();
    n.y = y();

    n.width = width();
    n.height = height();

    Database::instance().saveGeometry(n);
}