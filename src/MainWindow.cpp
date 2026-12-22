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

#include <algorithm>

MainWindow::MainWindow(const std::vector<NoteData>& loadedNotes)
{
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

    connect(quitAction, &QAction::triggered, this, [this] {
        for (const auto& entry : notes) {
            if (!entry.model->save()) {
                QMessageBox::warning(this, "Save", "Some changes could not be saved. Try quitting again.");
                return;
            }
        }
        qApp->quit();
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
    NoteData data;
    data.id = Database::instance().createNote();
    if (!data.id) {
        QMessageBox::warning(this, "Create", "Could not create the note.");
        return;
    }
    addNote(data);
}

void MainWindow::addNote(const NoteData& data)
{
    auto* model = new NoteModel(data, this);
    auto* window = new NoteWidget(*model);
    auto* preview = new EmbeddedNoteWidget(*model);
    notes.push_back({model, window, preview});
    notesLayout->insertWidget(notesLayout->count() - 1, preview);
    window->setGeometry(data.x, data.y, data.width, data.height);

    auto activate = [window] {
        window->show();
        window->raise();
        window->activateWindow();
    };
    connect(preview, &EmbeddedNoteWidget::activated, window, activate);
    connect(window, &NoteView::noteDeleted, this, &MainWindow::onNoteDeleted);
    connect(preview, &NoteView::noteDeleted, this, &MainWindow::onNoteDeleted);
    connect(model, &NoteModel::favoriteChanged, this, &MainWindow::orderNotes);
    connect(model, &NoteModel::saveFailed, this, [this] {
        auto* warning = new QMessageBox(QMessageBox::Warning, "Save",
            "Could not save the note. Retrying in three seconds.",
            QMessageBox::Ok, this);
        warning->setAttribute(Qt::WA_DeleteOnClose);
        warning->show();
    });
    auto filter = [this, model, preview] {
        preview->setVisible(model->data().matches(searchEdit->text().trimmed()));
    };
    connect(model, &NoteModel::contentChanged, preview, filter);
    filter();
    window->show();
}

void MainWindow::showAllNotes()
{
    for (const auto& entry : notes)
        entry.window->show();
}

void MainWindow::hideAllNotes()
{
    for (const auto& entry : notes)
        entry.window->hide();
}

void MainWindow::searchNotes()
{
    SearchDialog dlg(this);
    std::vector<NoteData> snapshot;
    for (const auto& entry : notes)
        snapshot.push_back(entry.model->data());
    dlg.setNotes(snapshot);
    connect(&dlg, &SearchDialog::noteActivated, this, [this](int id) {
        for (const auto& entry : notes) {
            if (entry.model->data().id == id) {
                entry.window->show();
                entry.window->raise();
                entry.window->activateWindow();
                break;
            }
        }
    });
    dlg.exec();
}

void MainWindow::filterNotes()
{
    const auto pattern = searchEdit->text().trimmed();
    for (const auto& entry : notes)
        entry.preview->setVisible(entry.model->data().matches(pattern));
}

void MainWindow::orderNotes()
{
    std::stable_partition(notes.begin(), notes.end(), [](const Entry& entry) {
        return entry.model->data().favorite;
    });
    int index = 0;
    for (const auto& entry : notes) {
        if (notesLayout->itemAt(index)->widget() != entry.preview) {
            notesLayout->removeWidget(entry.preview);
            notesLayout->insertWidget(index, entry.preview);
        }
        ++index;
    }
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
    notesLayout->removeWidget(entry.preview);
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
