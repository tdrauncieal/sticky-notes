#include "MainWindow.h"
#include "Database.h"
#include "NoteWidget.h"

#include <QMenuBar>
#include <QAction>
#include <QMenu>
#include <QApplication>
#include <QSystemTrayIcon>
#include <QIcon>

MainWindow::MainWindow()
{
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
