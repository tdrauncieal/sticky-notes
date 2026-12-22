#pragma once

#include <QMainWindow>
#include <QPointer>
#include <QHash>
#include <QCloseEvent>
#include <vector>

class NoteWidget;
class QSystemTrayIcon;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class NoteModel;
class NoteGroupManager;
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
    bool eventFilter(QObject* watched, QEvent* event) override;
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
    NoteGroupManager* groups;
    void createAt(int parentId);
    NoteWidget* addNote(const NoteData& data);
    void orderNotes();
    void saveSettings();
    QPointer<NoteWidget> newlyCreated;
    QString newNoteColor;
    QSize newNoteSize;
    QPoint cascadeStep{28, 28};
    std::vector<Entry> notes;
    QHash<int, QList<EmbeddedNoteWidget*>> panelChildren;
    QSystemTrayIcon* trayIcon;
    QLineEdit* searchEdit;
    QScrollArea *scrollArea;
    QWidget *notesContainer;
    QVBoxLayout *notesLayout;
    bool m_initiallyVisible = true;
};
