#pragma once

#include <QMainWindow>
#include <vector>

class NoteWidget;
class QSystemTrayIcon;
class QLineEdit;
class QListWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow();

private slots:
    void createNote();
    void showAllNotes();
    void hideAllNotes();
    void searchNotes();
    void filterNotes();

private:
    void addNoteToList(NoteWidget *note);
    NoteWidget* findNote(int id) const;

private:
    std::vector<NoteWidget*> notes;
    QSystemTrayIcon* trayIcon;
    QLineEdit* searchEdit;
    QListWidget* notesList;
};
