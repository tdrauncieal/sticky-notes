#pragma once

#include "LinkHandler.h"
#include <QObject>
#include <QPoint>
#include <QVector>

class QTextEdit;
class QCompleter;
class QMenu;
class QAction;

// The original editor owns the undo stack. The read-only layer is disposable.
class MarkdownEditor : public QObject
{
    Q_OBJECT
public:
    explicit MarkdownEditor(QTextEdit* editor, NoteGroupManager* groups = nullptr, int noteId = 0);
    void addActions(QMenu* menu, QPoint pos = {-1, -1});

    void toggleTask(int blockNumber);

signals:
    void taskToggled();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    NoteGroupManager* groups;
    int noteId;
    QCompleter* completer = nullptr;
    int completionStart = -1;
    void suggestNotes();
    void insertTarget(const QString& address, const QString& title);
    TextLink linkAt(QTextEdit* view, QPoint pos) const;
    TextLink linkAtCursor() const;
    void editLink(const TextLink& link);
    void linkActions(QMenu* menu, const TextLink& link);
    bool continueList();
    void refresh();
    void toggle(const QString& marker);
    QTextEdit* source;
    QTextEdit* reading;
    QVector<int> offsets;
    QList<QAction*> actions;
    bool hasInternalLinks = false;
    bool dirty = true;
};
