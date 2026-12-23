#include "MainWindow.h"
#include "NoteGroupManager.h"
#include "Database.h"
#include "NoteWidget.h"
#include "SearchDialog.h"
#include "SearchResultWidget.h"
#include "EmbeddedNoteWidget.h"

#include <QMenuBar>
#include <QAction>
#include <QMenu>
#include <QApplication>
#include <QSystemTrayIcon>
#include <QIcon>
#include <QInputDialog>
#include <QMessageBox>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QSettings>
#include <QScreen>
#include <QCursor>
#include <QPushButton>

#include <algorithm>

MainWindow::MainWindow(const std::vector<NoteData>& loadedNotes)
{
    groups = new NoteGroupManager(this);
    connect(groups, &NoteGroupManager::hierarchyChanged, this, &MainWindow::orderNotes);
    connect(groups, &NoteGroupManager::createChild, this, &MainWindow::createAt);
    setWindowFlag(Qt::WindowStaysOnTopHint);
    scrollArea = new QScrollArea;

    notesContainer =
        new QWidget;

    notesLayout =
        new QVBoxLayout(
            notesContainer);
    notesLayout->addStretch();

    scrollArea->setWidget(
        notesContainer);

    scrollArea->setWidgetResizable(
        true);

    auto *central =
        new QWidget(this);

    auto *layout =
        new QVBoxLayout(central);

    auto *topLayout =
        new QHBoxLayout;

    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(
        tr("Search all notes..."));

    auto *newButton =
        new QPushButton("+");

    topLayout->addWidget(searchEdit);
    topLayout->addWidget(newButton);

    layout->addLayout(topLayout);
    layout->addWidget(scrollArea);

    newButton->setFixedSize(40, 40);

    QFont f = newButton->font();
    f.setBold(true);
    f.setPointSize(18);

    newButton->setFont(f);

    newButton->setStyleSheet(R"(
        QPushButton {
            font-size: 22px;
            font-weight: bold;
            border-radius: 20px;
            min-width: 40px;
            min-height: 40px;
        }

        QPushButton:hover {
            background: palette(highlight);
        }

        QPushButton:pressed {
            padding-top: 1px;
            padding-left: 1px;
        }
    )");

    connect(newButton,
        &QPushButton::clicked,
        this,
        &MainWindow::createNote);

    setCentralWidget(central);

    //
    // System Tray
    //
    trayIcon = new QSystemTrayIcon(this);

    trayIcon->setToolTip("Sticky Notes");

    trayIcon->setIcon(
        QIcon::fromTheme("accessories-text-editor")
    );

    auto *trayMenu = new QMenu(this);

    auto *panelAction =
        trayMenu->addAction(tr("Show panel"));

    trayMenu->addSeparator();

    auto *newAction =
        trayMenu->addAction(tr("New note"));

    auto *searchAction =
        trayMenu->addAction(tr("Search..."));

    auto *showAction =
        trayMenu->addAction(tr("Show all"));

    auto *hideAction =
        trayMenu->addAction(tr("Hide all"));

    trayMenu->addSeparator();

    trayMenu->addAction(tr("Roll up all"), this, [this] {
        for (const auto& entry : notes)
            entry.window->setRolledUp(true);
    });
    trayMenu->addAction(tr("Expand all"), this, [this] {
        for (const auto& entry : notes)
            entry.window->setRolledUp(false);
    });
    trayMenu->addSeparator();

    auto *quitAction =
        trayMenu->addAction(tr("Quit"));

    connect(newAction,
            &QAction::triggered,
            this,
            &MainWindow::createNote);

    connect(showAction,
            &QAction::triggered,
            this,
            &MainWindow::showAllNotes);

    connect(hideAction,
            &QAction::triggered,
            this,
            &MainWindow::hideAllNotes);

    connect(quitAction, &QAction::triggered, this, [this] {
        for (const auto& entry : notes) {
            if (!entry.model->save()) {
                QMessageBox::warning(this, tr("Save"), tr("Some changes could not be saved. Try quitting again."));
                return;
            }
        }
        // quit() closes each window, persisting an unintended manual hide.
        QCoreApplication::exit(0);
    });

    connect(searchAction,
            &QAction::triggered,
            this,
            &MainWindow::searchNotes);

    connect(searchEdit,
            &QLineEdit::textChanged,
            this,
            &MainWindow::filterNotes);

    connect(panelAction,
            &QAction::triggered,
            this,
            [this]()
            {
                QSettings settings(
                    "sticky-notes",
                    "sticky-notes");

                settings.setValue(
                    "mainwindow/visible",
                    true);

                showNormal();
                raise();
                activateWindow();
            });

    connect(qApp, &QApplication::aboutToQuit, this, [this] {
        saveSettings();
        for (const auto& entry : notes)
            entry.model->save();
    });

    trayIcon->setContextMenu(trayMenu);
    trayIcon->show();
    if (QSystemTrayIcon::isSystemTrayAvailable() && !trayIcon->icon().isNull())
        qApp->setQuitOnLastWindowClosed(false);

    for (const auto& data : loadedNotes)
        addNote(data);
    groups->sync();
    orderNotes();

    QSettings settings("sticky-notes", "sticky-notes");
    restoreGeometry(
        settings.value(
            "mainwindow/geometry")
                .toByteArray());

    m_initiallyVisible = qApp->quitOnLastWindowClosed() ||
        settings.value(
            "mainwindow/visible",
            true).toBool();
}

MainWindow::~MainWindow()
{
    for (const auto& entry : notes)
        delete entry.window;
}

void MainWindow::createNote()
{
    createAt(0);
}

void MainWindow::createAt(int parentId)
{
    auto* parentNote = groups->window(parentId);
    if (parentId && (!parentNote || parentNote->data().parentId))
        return;
    NoteData data;
    data.parentId = parentId;
    if (parentNote)
        data.color = parentNote->data().color;
    else if (!newNoteColor.isEmpty())
        data.color = newNoteColor;
    // SQLite assigns increasing IDs. Favorite sorting changes the panel order.
    const auto latest = std::max_element(notes.begin(), notes.end(), [](const Entry& a, const Entry& b) {
        return a.model->data().id < b.model->data().id;
    });
    auto* lastCreated = latest == notes.end() ? nullptr : latest->window;
    if (parentNote) {
        lastCreated = parentNote;
        for (const auto& entry : notes)
            if (entry.model->data().parentId == parentId &&
                (lastCreated == parentNote || entry.window->id() > lastCreated->id()))
                lastCreated = entry.window;
    }
    QScreen* target = lastCreated ? lastCreated->screen() : QGuiApplication::screenAt(QCursor::pos());
    const QRect area = (target ? target : screen())->availableGeometry();
    const QSize requested = newNoteSize.isValid() ? newNoteSize : QSize(data.width, data.height);
    const QSize size = requested.boundedTo(area.size());
    QPoint origin = area.topLeft() + QPoint(data.x, data.y);
    if (lastCreated) {
        origin = lastCreated->pos();
        const QRect next(origin + cascadeStep, size);
        if (next.left() < area.left() || next.right() > area.right())
            cascadeStep.rx() *= -1;
        if (next.top() < area.top() || next.bottom() > area.bottom())
            cascadeStep.ry() *= -1;
        origin += cascadeStep;
    }

    origin.setX(qBound(area.left(), origin.x(), area.right() - size.width() + 1));
    origin.setY(qBound(area.top(), origin.y(), area.bottom() - size.height() + 1));
    QRect placement(origin, size);
    bool minimizePanel = false;
    if (isVisible() && !isMinimized() && placement.intersects(frameGeometry())) {
        // Try the nearest side of the panel before minimizing it.
        const QRect panel = frameGeometry();
        QRect best;
        for (const auto& point : {
                 QPoint(panel.right() + 1, origin.y()), QPoint(panel.left() - size.width(), origin.y()),
                 QPoint(origin.x(), panel.bottom() + 1), QPoint(origin.x(), panel.top() - size.height())}) {
            const QRect candidate(point, size);
            if (area.contains(candidate) &&
                (best.isNull() || (point - origin).manhattanLength() < (best.topLeft() - origin).manhattanLength()))
                best = candidate;
        }
        if (best.isValid())
            placement = best;
        else
            minimizePanel = true;
    }

    data.x = placement.x();
    data.y = placement.y();
    data.width = size.width();
    data.height = size.height();
    data.id = Database::instance().createNote(data);
    if (!data.id) {
        QMessageBox::warning(this, tr("Create"), tr("Could not create the note."));
        return;
    }
    if (minimizePanel)
        showMinimized();
    newlyCreated = addNote(data);
    orderNotes();
    groups->activate(data.id);
}

NoteWidget* MainWindow::addNote(const NoteData& data)
{
    auto* model = new NoteModel(data, this);
    auto* window = new NoteWidget(*model, groups);
    window->installEventFilter(this);
    connect(model, &NoteModel::colorSelected, this, [this](const QString& color) {
        newNoteColor = color;
    });
    auto* preview = new EmbeddedNoteWidget(*model, nullptr, groups);
    notes.push_back({model, window, preview});
    notesLayout->insertWidget(notesLayout->count() - 1, preview);

    groups->add(model, window);
    connect(preview, &EmbeddedNoteWidget::taskClicked, window, &NoteWidget::toggleTask);
    connect(preview, &EmbeddedNoteWidget::activated, groups, &NoteGroupManager::activate);
    connect(window, &NoteView::noteDeleted, this, &MainWindow::onNoteDeleted);
    connect(preview, &NoteView::noteDeleted, this, &MainWindow::onNoteDeleted);
    connect(model, &NoteModel::favoriteChanged, this, &MainWindow::orderNotes);
    connect(model, &NoteModel::saveFailed, this, [this] {
        auto* warning = new QMessageBox(QMessageBox::Warning, tr("Save"),
            tr("Could not save the note. Retrying in three seconds."),
            QMessageBox::Ok, this);
        warning->setAttribute(Qt::WA_DeleteOnClose);
        warning->show();
    });
    connect(preview, &EmbeddedNoteWidget::expansionChanged, this, &MainWindow::filterNotes);
    connect(model, &NoteModel::contentChanged, this, [this] {
        if (!searchEdit->text().trimmed().isEmpty())
            filterNotes();
    });

    connect(window, &NoteWidget::expandedSizeChanged, this, [this](QSize size) {
        newNoteSize = size;
    });
    return window;
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    // Give a new note priority until the user leaves it. Show events may
    // already have queued a panel raise before addNote returned.
    if (watched == newlyCreated && (event->type() == QEvent::WindowDeactivate ||
                                   event->type() == QEvent::Hide))
        newlyCreated.clear();

    if ((event->type() == QEvent::Show || event->type() == QEvent::WindowActivate ||
         event->type() == QEvent::ZOrderChange) &&
        qobject_cast<NoteWidget*>(watched) && isVisible() && !isMinimized()) {
        QTimer::singleShot(0, this, [this] {
            if (!newlyCreated && isVisible() && !isMinimized())
                raise();
        });
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::showAllNotes()
{
    groups->setAllVisible(true);
}

void MainWindow::hideAllNotes()
{
    groups->setAllVisible(false);
}

void MainWindow::searchNotes()
{
    SearchDialog dlg(this);
    std::vector<NoteData> snapshot;
    for (const auto& entry : notes)
        snapshot.push_back(entry.model->data());
    dlg.setNotes(snapshot);
    connect(&dlg, &SearchDialog::noteActivated, groups, &NoteGroupManager::activate);
    dlg.exec();
}

void MainWindow::filterNotes()
{
    const auto pattern = searchEdit->text().trimmed();
    const bool searching = !pattern.isEmpty();
    for (const auto& entry : notes) {
        auto* root = entry.preview;
        if (root->data().parentId)
            continue;

        const auto children = panelChildren.value(root->id());
        int matches = 0;
        EmbeddedNoteWidget* last = nullptr;
        for (auto* child : children) {
            const bool match = !searching || child->data().matches(pattern);
            if (match) {
                ++matches;
                last = child;
            }
            child->setVisible(match && (searching || root->isExpanded()));
        }
        for (auto* child : children)
            child->setBranch(child == last);

        root->setGroupInfo(children.size(), matches, searching);
        root->setVisible(!searching || matches || root->data().matches(pattern));
    }
}

void MainWindow::orderNotes()
{
    // Partition before grouping so favorites lead within their own level.
    std::stable_partition(notes.begin(), notes.end(), [](const Entry& entry) {
        return entry.model->data().favorite;
    });

    panelChildren.clear();
    for (const auto& entry : notes) {
        if (int parent = entry.model->data().parentId) {
            panelChildren[parent].append(entry.preview);
            entry.preview->setGroupInfo(0, 0, false);
        } else {
            entry.preview->setBranch(false);
        }
    }

    int index = 0;
    auto place = [&](EmbeddedNoteWidget* preview) {
        if (notesLayout->itemAt(index)->widget() != preview) {
            notesLayout->removeWidget(preview);
            notesLayout->insertWidget(index, preview);
        }
        ++index;
    };
    for (const auto& entry : notes) {
        if (entry.model->data().parentId)
            continue;
        place(entry.preview);
        const auto children = panelChildren.value(entry.model->data().id);
        for (auto* child : children)
            place(child);
    }
    filterNotes();
}

void MainWindow::onNoteDeleted(int id)
{
    auto it = std::find_if(notes.begin(), notes.end(), [id](const Entry& entry) {
        return entry.model->data().id == id;
    });
    if (it == notes.end())
        return;

    const auto entry = *it;
    notes.erase(it);
    groups->remove(id);
    notesLayout->removeWidget(entry.preview);
    orderNotes();
    entry.preview->hide();
    entry.window->hide();
    entry.preview->deleteLater();
    entry.window->deleteLater();
    entry.model->deleteLater();
}

void MainWindow::saveSettings()
{
    QSettings settings("sticky-notes", "sticky-notes");
    settings.setValue("mainwindow/geometry", saveGeometry());
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveSettings();
    QSettings settings("sticky-notes", "sticky-notes");
    settings.setValue("mainwindow/visible", false);
    QMainWindow::closeEvent(event);
}

bool MainWindow::isInitiallyVisible() const
{
    return m_initiallyVisible;
}
