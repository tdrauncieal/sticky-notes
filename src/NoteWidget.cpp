#include "NoteWidget.h"
#include "MarkdownEditor.h"

#include <QTextEdit>
#include <QVBoxLayout>
#include <QMouseEvent>
#include <QEvent>
#include <QWidget>
#include <QPushButton>
#include <QWheelEvent>
#include <QMenu>
#include <QContextMenuEvent>
#include <QLabel>
#include <QResizeEvent>
#include <QLineEdit>
#include <QPainterPath>
#include <QPainter>
#include <QRegion>

NoteWidget::NoteWidget(NoteModel& source, NoteGroupManager* groups)
    : NoteView(source)
{
    setWindowFlags(
        Qt::Tool |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint
    );

    setWindowTitle("Post-it");
    setAttribute(Qt::WA_TranslucentBackground);

    groupButton = new QPushButton(handle);
    groupButton->setObjectName("groupButton");
    groupButton->setFixedHeight(20);
    groupButton->hide();
    QPixmap icon(32, 32);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setPen(QPen(groupButton->palette().buttonText().color(), 2));
    painter.drawRect(3, 3, 19, 19);
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillRect(10, 10, 19, 19, Qt::black);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.drawRect(10, 10, 19, 19);
    painter.end();
    icon.setDevicePixelRatio(2);
    groupButton->setIcon(QIcon(icon));
    handleLayout->addWidget(groupButton);
    connect(groupButton, &QPushButton::clicked, this, &NoteWidget::toggleGroupRequested);
    groupButton->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(groupButton, &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
        QMenu menu(this);
        emit groupMenuRequested(&menu);
        menu.exec(groupButton->mapToGlobal(pos));
    });

    rollButton = new QPushButton(handle);
    rollButton->setObjectName("rollButton");
    rollButton->setFixedSize(20, 20);
    handleLayout->addWidget(rollButton);
    connect(rollButton, &QPushButton::clicked, this, [this] {
        emit groupRaiseRequested();
        setRolledUp(!data().rolledUp);
    });

    auto *closeButton = new QPushButton("×");
    closeButton->setFixedSize(20, 20);

    handleLayout->addWidget(closeButton, 0);

    titleEdit->installEventFilter(this);
    handle->installEventFilter(this);
    editor->installEventFilter(this);

    editor->setPlainText(data().text);
    markdown = new MarkdownEditor(editor, groups, id());
    connect(markdown, &MarkdownEditor::taskToggled, this, &NoteWidget::save);
    editor->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(
        editor,
        &QTextEdit::customContextMenuRequested,
        this,
        [this](const QPoint &pos)
        {
            auto *menu =
                editor->createStandardContextMenu();

            menu->addSeparator();
            markdown->addActions(menu, pos);
            menu->addSeparator();
            auto *noteMenu = menu->addMenu(tr("Note actions"));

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

    updateColorTheme();
    auto edit = [this] { model.edit(titleEdit->text(), editor->toPlainText()); };
    connect(titleEdit, &QLineEdit::textChanged, this, edit);
    connect(editor, &QTextEdit::textChanged, this, edit);
    connect(titleEdit, &QLineEdit::editingFinished, this, [this] {
        editingTitle = false;
        titleEdit->setReadOnly(true);
        save();
    });

    resizeHandle->show();
    resizeHandle->raise();
    resizeHandle->installEventFilter(this);

    setGeometry(data().x, data().y, data().width, data().height);
    applyRollState(data().rolledUp);

    connect(closeButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            close();
        });
}

void NoteWidget::toggleTask(int blockNumber)
{
    markdown->toggleTask(blockNumber);
}

void NoteWidget::setGroupButton(int count, bool expanded)
{
    groupButton->setVisible(count > 0);
    if (!count)
        return;
    groupButton->setText(QString::number(count));
    groupButton->setFixedWidth(24 + groupButton->fontMetrics().horizontalAdvance(groupButton->text()));
    const QString label = expanded ? tr("Hide subnotes") : tr("Show subnotes");
    groupButton->setAccessibleName(label);
    groupButton->setToolTip(tr("%1 · Right-click to manage").arg(label));
}

void NoteWidget::setRolledUp(bool rolledUp)
{
    if (rolledUp == data().rolledUp)
        return;

    applyRollState(rolledUp);
    saveGeometry();
}

void NoteWidget::applyRollState(bool rolledUp)
{
    if (rolledUp) {
        expandedHeight = height();
        editor->hide();
        resizeHandle->hide();
        setFixedHeight(handle->height());
    } else if (expandedHeight > 0) {
        setMaximumHeight(QWIDGETSIZE_MAX);
        setMinimumHeight(0);
        editor->show();
        resizeHandle->show();
        resize(width(), expandedHeight);
        expandedHeight = 0;
        emit expandedSizeChanged(size());
    }

    rollButton->setText(rolledUp ? "▾" : "▴");
    rollButton->setAccessibleName(rolledUp ? tr("Expand note") : tr("Roll up note"));
    rollButton->setToolTip(rolledUp
        ? tr("Expand note (scroll down over the title)")
        : tr("Roll up note (scroll up over the title)"));
}

void NoteWidget::closeEvent(QCloseEvent *event)
{
    save();
    saveGeometry();
    emit hideRequested();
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
        if (event->type() == QEvent::Wheel && !dragging) {
            auto *wheel = static_cast<QWheelEvent*>(event);
            const int delta = wheel->angleDelta().y();
            if (delta != 0) {
                emit groupRaiseRequested();
                setRolledUp(delta > 0);
                wheel->accept();
                return true;
            }
        }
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
    if (isVisible() && expandedHeight == 0)
        emit expandedSizeChanged(event->size());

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
    // Moving or hiding a rolled-up note must preserve its expanded height.
    const int savedHeight = expandedHeight > 0 ? expandedHeight : height();
    model.setGeometry(QRect(pos(), QSize(width(), savedHeight)), expandedHeight > 0);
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
    emit groupMenuRequested(&menu);
    menu.addSeparator();
    auto *colorMenu =
        menu.addMenu(tr("Color"));

    addAction(
        *colorMenu,
        tr("Yellow"),
        [this]()
        {
            model.setColor("#FFF59D");
        });

    addAction(
        *colorMenu,
        tr("Green"),
        [this]()
        {
            model.setColor("#A5D6A7");
        });

    addAction(
        *colorMenu,
        tr("Blue"),
        [this]()
        {
            model.setColor("#90CAF9");
        });

    addAction(
        *colorMenu,
        tr("Pink"),
        [this]()
        {
            model.setColor("#F8BBD0");
        });

    menu.addSeparator();

    addAction(
        menu,
        tr("Delete note"),
        [this]()
        {
            deleteNote();
        });
}
