#pragma once

#include <QMainWindow>
#include <QCloseEvent>
#include <vector>

class NoteWidget;
class QSystemTrayIcon;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class NoteModel;
struct NoteData;
class EmbeddedNoteWidget;
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const std::vector<NoteData>& loadedNotes);
    ~MainWindow() override;
    bool isInitiallyVisible() const;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void createNote();
    void showAllNotes();
    void hideAllNotes();
    void searchNotes();
    void filterNotes();
    void onNoteDeleted(int id);

private:
    struct Entry {
        NoteModel* model;
        NoteWidget* window;
        EmbeddedNoteWidget* preview;
    };
    void addNote(const NoteData& data);
    void orderNotes();
    void saveSettings();
    std::vector<Entry> notes;
    QSystemTrayIcon* trayIcon;
    QLineEdit* searchEdit;
    QScrollArea *scrollArea;
    QWidget *notesContainer;
    QVBoxLayout *notesLayout;
    bool m_initiallyVisible = true;
};
