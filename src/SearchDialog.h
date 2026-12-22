#pragma once
#include "Database.h"

#include <QDialog>
#include <vector>

class QLineEdit;
class QListWidget;
class QListWidgetItem;

class SearchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SearchDialog(QWidget *parent = nullptr);

    void setNotes(
        const std::vector<NoteData>& notes);

signals:
    void noteActivated(int noteId);

private slots:
    void filter();
    void itemActivated(QListWidgetItem *item);

private:
    std::vector<NoteData> m_notes;

    QLineEdit *searchEdit;
    QListWidget *results;
};