#pragma once

#include <QObject>
#include <QVector>

class QTextEdit;
class QMenu;
class QAction;

// The original editor owns the undo stack. The read-only layer is disposable.
class MarkdownEditor : public QObject
{
public:
    explicit MarkdownEditor(QTextEdit* editor);
    void addActions(QMenu* menu);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refresh();
    void toggle(const QString& marker);
    QTextEdit* source;
    QTextEdit* reading;
    QVector<int> offsets;
    QList<QAction*> actions;
    bool dirty = true;
};
