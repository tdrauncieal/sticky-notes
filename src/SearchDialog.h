#pragma once

#include <QDialog>
#include <vector>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class NoteWidget;

class SearchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SearchDialog(QWidget *parent = nullptr);

    void setNotes(
        const std::vector<NoteWidget*>& notes);

signals:
    void noteActivated(int noteId);

private slots:
    void filter();
    void itemActivated(QListWidgetItem *item);

private:
    std::vector<NoteWidget*> m_notes;

    QLineEdit *searchEdit;
    QListWidget *results;
};