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
#include <QPainterPath>
#include <QRegion>
#include <QApplication>
#include <QClipboard>

NoteWidget::NoteWidget(int id)
    : NoteView(id)
{
    setWindowFlags(
        Qt::Window |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint
    );

    setWindowTitle("Post-it");
    setAttribute(Qt::WA_TranslucentBackground);

    auto *closeButton = new QPushButton("×");
    closeButton->setFixedSize(20, 20);

    handleLayout->addWidget(closeButton, 0);

    titleEdit->installEventFilter(this);
    handle->installEventFilter(this);
    editor->installEventFilter(this);

    editor->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(
        editor,
        &QTextEdit::customContextMenuRequested,
        this,
        [this](const QPoint &pos)
        {
            auto *menu =
                editor->createStandardContextMenu();
            
            auto *plainPaste = menu->addAction("Paste Without Formatting");
            connect(plainPaste, &QAction::triggered, this, [this]() {
                const QClipboard *clipboard = QApplication::clipboard();
                editor->insertPlainText(clipboard->text());
            });

            menu->addSeparator();
            auto *noteMenu = menu->addMenu("Note actions");

            addNoteActions(*noteMenu);

            menu->exec(
                editor->mapToGlobal(pos));

            delete menu;
        });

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
    addNoteActions(menu);
    menu.exec(event->globalPos());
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

    QPainterPath path;
    path.addRoundedRect( rect(), 8, 8);
    setMask( QRegion( path.toFillPolygon() .toPolygon()));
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

QAction* NoteWidget::addAction(
    QMenu& menu,
    const QString& text,
    std::function<void()> handler)
{
    auto *action =
        menu.addAction(text);

    connect(action,
            &QAction::triggered,
            this,
            handler);

    return action;
}

void NoteWidget::addNoteActions(QMenu& menu)
{
    auto *colorMenu =
        menu.addMenu("Color");

    addAction(
        *colorMenu,
        "Yellow",
        [this]()
        {
            setColor("#FFF59D");
            save();
        });

    addAction(
        *colorMenu,
        "Green",
        [this]()
        {
            setColor("#A5D6A7");
            save();
        });

    addAction(
        *colorMenu,
        "Blue",
        [this]()
        {
            setColor("#90CAF9");
            save();
        });

    addAction(
        *colorMenu,
        "Pink",
        [this]()
        {
            setColor("#F8BBD0");
            save();
        });

    menu.addSeparator();

    addAction(
        menu,
        "Delete note",
        [this]()
        {
            deleteNote();
        });
}
