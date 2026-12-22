#pragma once

#include <QMainWindow>
#include <QCloseEvent>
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
    bool isInitiallyVisible() const;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void createNote();
    void showAllNotes();
    void hideAllNotes();
    void searchNotes();
    void filterNotes();
    void refreshEmbeddedNotes();
    void updateEmbeddedNote(int id);
    void onNoteDeleted(int id);

private:
    void addEmbeddedNote(NoteWidget *source);
    NoteWidget* findNote(int id) const;
    EmbeddedNoteWidget* findEmbedded(int id) const;
    void sortNotes();
    void saveSettings();

private:
    std::vector<NoteWidget*> notes;
    std::vector<EmbeddedNoteWidget*> embeddedNotes;
    QSystemTrayIcon* trayIcon;
    QLineEdit* searchEdit;
    QScrollArea *scrollArea;
    QWidget *notesContainer;
    QVBoxLayout *notesLayout;
    bool m_initiallyVisible = true;
};
