#pragma once

#include <QMainWindow>
#include <vector>

class NoteWidget;
class QSystemTrayIcon;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow();

private slots:
    void createNote();
    void showAllNotes();
    void hideAllNotes();

private:
    std::vector<NoteWidget*> notes;
    QSystemTrayIcon* trayIcon;
};
