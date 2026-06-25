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

    layout->addWidget(searchEdit);
    layout->addWidget(scrollArea);

    setCentralWidget(central);

    //
    // Classic menu
    //
    auto *action =
        new QAction("New note", this);

    menuBar()->addAction(action);

    connect(action,
            &QAction::triggered,
            this,
            &MainWindow::createNote);

    //
    // System Tray
    //
    trayIcon = new QSystemTrayIcon(this);

    trayIcon->setToolTip("Sticky Notes");

    trayIcon->setIcon(
        QIcon::fromTheme("accessories-text-editor")
    );

    auto *trayMenu = new QMenu(this);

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

        note->move(n.x, n.y);
        note->resize(n.width, n.height);

        note->show();

        notes.push_back(note);
        connect(note,
                &NoteView::noteChanged,
                this,
                &MainWindow::refreshEmbeddedNotes);
        addEmbeddedNote(note);
    }

    //
    // Optional: hide the main window
    //
    hide();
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

void MainWindow::refreshEmbeddedNotes()
{
    for(auto *note : embeddedNotes)
        delete note;

    embeddedNotes.clear();

    for(auto *note : notes)
        addEmbeddedNote(note);

    filterNotes();
}

void MainWindow::onNoteDeleted(int id)
{
    //
    // delete NoteWidget
    //
    auto it =
        std::remove_if(
            notes.begin(),
            notes.end(),
            [id](auto *note)
            {
                if (note->id() != id)
                    return false;

                note->close();
                note->deleteLater();

                return true;
            });

    notes.erase(it, notes.end());

    //
    // rebuild previews
    //
    refreshEmbeddedNotes();
}
