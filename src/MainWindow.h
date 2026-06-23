#pragma once

#include <QMainWindow>
#include <vector>

class NoteWidget;
class QSystemTrayIcon;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class NoteView;
class EmbeddedNoteWidget;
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
    void refreshEmbeddedNotes();
    void onNoteDeleted(int id);

private:
    void addEmbeddedNote(NoteWidget *source);
    NoteWidget* findNote(int id) const;

private:
    std::vector<NoteWidget*> notes;
    std::vector<EmbeddedNoteWidget*> embeddedNotes;
    QSystemTrayIcon* trayIcon;
    QLineEdit* searchEdit;
    QScrollArea *scrollArea;
    QWidget *notesContainer;
    QVBoxLayout *notesLayout;
};
