#pragma once

#include <QWidget>
#include "NoteModel.h"

class QLineEdit;
class QTextEdit;
class QHBoxLayout;

class NoteView : public QWidget
{
    Q_OBJECT

public:
    explicit NoteView(NoteModel& model, QWidget *parent = nullptr);

    int id() const { return model.data().id; }
    const NoteData& data() const { return model.data(); }

signals:
    void noteDeleted(int id);

public slots:
    void deleteNote();

protected:
    NoteModel& model;
    QColor noteColor() const;
    QColor handleColor() const;
    QColor borderColor() const;
    virtual void updateColorTheme();


    QWidget *handle;
    QHBoxLayout *handleLayout;

    QLineEdit *titleEdit;
    QTextEdit *editor;

    bool editingTitle = false;
};