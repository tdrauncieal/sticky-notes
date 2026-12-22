#include "MainWindow.h"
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
#include <QPushButton>

MainWindow::MainWindow()
{
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(
        "Search all notes..."
    );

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
        "Search all notes...");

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
        trayMenu->addAction("Show panel");

    trayMenu->addSeparator();

    auto *newAction =
        trayMenu->addAction("New note");

    auto *searchAction =
        trayMenu->addAction("Search...");

    auto *showAction =
        trayMenu->addAction("Show all");

    auto *hideAction =
        trayMenu->addAction("Hide all");

    trayMenu->addSeparator();

    auto *quitAction =
        trayMenu->addAction("Quit");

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

    connect(quitAction,
            &QAction::triggered,
            qApp,
            &QApplication::quit);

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

    connect(qApp,
            &QApplication::aboutToQuit,
            this,
            [this]()
            {
                QSettings settings(
                    "sticky-notes",
                    "sticky-notes");

                restoreGeometry(
                    settings.value(
                        "mainwindow/geometry")
                            .toByteArray());
            });

    trayIcon->setContextMenu(trayMenu);
    trayIcon->show();

    //
    // Load existing notes
    //
    auto loadedNotes =
        Database::instance().loadNotes();

    for (auto &n : loadedNotes)
    {
        auto *note =
            new NoteWidget(n.id);

        note->setText(n.text);
        note->setColor(n.color);
        note->setTitle(n.title);
        note->setFavorite(n.favorite);

        note->move(n.x, n.y);
        note->resize(n.width, n.height);

        note->show();

        notes.push_back(note);
        connect(note,
                &NoteView::noteChanged,
                this,
                &MainWindow::refreshEmbeddedNotes);

        connect(note,
                &NoteView::contentUpdated,
                this,
                &MainWindow::updateEmbeddedNote);

        addEmbeddedNote(note);
    }

    refreshEmbeddedNotes();

    QSettings settings(
        "sticky-notes",
        "sticky-notes");

    restoreGeometry(
        settings.value(
            "mainwindow/geometry")
                .toByteArray());

    m_initiallyVisible =
        settings.value(
            "mainwindow/visible",
            true).toBool();
}

void MainWindow::createNote()
{
    int id =
        Database::instance().createNote();

    auto *note =
        new NoteWidget(id);

    note->show();

    notes.push_back(note);
    connect(note,
            &NoteView::noteChanged,
            this,
            &MainWindow::refreshEmbeddedNotes);

    connect(note,
        &NoteView::noteDeleted,
        this,
        &MainWindow::onNoteDeleted);

    addEmbeddedNote(note);
}

void MainWindow::showAllNotes()
{
    for (auto *note : notes)
    {
        if (note)
            note->show();
    }
}

void MainWindow::hideAllNotes()
{
    for (auto *note : notes)
    {
        if (note)
            note->hide();
    }
}

void MainWindow::searchNotes()
{
    SearchDialog dlg(this);

    dlg.setNotes(notes);

    connect(&dlg,
            &SearchDialog::noteActivated,
            this,
            [this](int id)
            {
                for(auto *note : notes)
                {
                    if(note->id() != id)
                        continue;

                    note->show();

                    note->raise();
                    note->activateWindow();

                    break;
                }
            });

    dlg.exec();
}

void MainWindow::addEmbeddedNote(
    NoteWidget *source)
{
    auto *embedded =
        new EmbeddedNoteWidget(
            source->id());

    embedded->setTitle(
        source->title());

    embedded->setText(
        source->text());

    embedded->setColor(
        source->color());

    embedded->setFavorite(source->isFavorite());

    notesLayout->insertWidget(
        notesLayout->count() - 1,
        embedded);

    embeddedNotes.push_back(
        embedded);

    connect(embedded,
        &NoteView::noteDeleted,
        this,
        &MainWindow::onNoteDeleted);

    connect(
        embedded,
        &EmbeddedNoteWidget::activated,
        this,
        [this](int id)
        {
            auto *note =
                findNote(id);

            if (!note)
                return;

            note->show();
            note->raise();
            note->activateWindow();
        });

    connect(embedded,
            &NoteView::favoriteChanged,
            this,
            [this](int id, bool value)
            {
                auto *note = findNote(id);
                if (!note)
                    return;

                note->setFavorite(value);
                refreshEmbeddedNotes();
            });
}

void MainWindow::filterNotes()
{
    QString pattern =
        searchEdit->text();

    for(auto *note : embeddedNotes)
    {
        bool visible =
            note->title()
                .contains(
                    pattern,
                    Qt::CaseInsensitive)
            ||
            note->text()
                .contains(
                    pattern,
                    Qt::CaseInsensitive);

        note->setVisible(
            visible);
    }
}

NoteWidget* MainWindow::findNote(int id) const
{
    for (auto* note : notes)
    {
        if (!note)
            continue;

        if (note->id() == id)
            return note;
    }

    return nullptr;
}

void MainWindow::sortNotes()
{
    std::stable_sort(
        notes.begin(),
        notes.end(),
        [](const NoteWidget *a,
           const NoteWidget *b)
        {
            return a->isFavorite() >
                   b->isFavorite();
        });
}

void MainWindow::refreshEmbeddedNotes()
{
    sortNotes();

    while (notesLayout->count() > 1)
    {
        notesLayout->takeAt(0);
    }

    for (auto *source : notes)
    {
        auto *embedded =
            findEmbedded(source->id());

        if (!embedded)
            continue;

        embedded->setTitle(source->title());
        embedded->setText(source->text());
        embedded->setColor(source->color());
        embedded->setFavorite(source->isFavorite());

        notesLayout->insertWidget(
            notesLayout->count() - 1,
            embedded);
    }

    filterNotes();
}

void MainWindow::onNoteDeleted(int id)
{
    auto it =
        std::remove_if(
            embeddedNotes.begin(),
            embeddedNotes.end(),
            [id](auto *note)
            {
                if (note->id() != id)
                    return false;

                note->close();
                note->deleteLater();

                return true;
            });

    embeddedNotes.erase(
        it,
        embeddedNotes.end());
}

EmbeddedNoteWidget* MainWindow::findEmbedded(int id) const
{
    for (auto *note : embeddedNotes)
    {
        if (note->id() == id)
            return note;
    }

    return nullptr;
}

void MainWindow::closeEvent(
    QCloseEvent *event)
{
    QSettings settings(
        "sticky-notes",
        "sticky-notes");

    settings.setValue(
        "mainwindow/geometry",
        saveGeometry());

    settings.setValue(
        "mainwindow/visible",
        false);
    // hide();quitAction
    // event->ignore();
}

bool MainWindow::isInitiallyVisible() const
{
    return m_initiallyVisible;
}

void MainWindow::updateEmbeddedNote(int id)
{
    auto *note = findNote(id);
    auto *embedded = findEmbedded(id);

    if (!note || !embedded)
        return;

    embedded->setTitle(note->title());
    embedded->setText(note->text());
}