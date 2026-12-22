#pragma once

#include <QObject>
#include <QVector>

class QTextEdit;
class QMenu;
class QAction;

// The original editor owns the undo stack. The read-only layer is disposable.
class MarkdownEditor : public QObject
{
    Q_OBJECT
public:
    explicit MarkdownEditor(QTextEdit* editor);
    void addActions(QMenu* menu);

    void toggleTask(int blockNumber);

signals:
    void taskToggled();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool continueList();
    void refresh();
    void toggle(const QString& marker);
    QTextEdit* source;
    QTextEdit* reading;
    QVector<int> offsets;
    QList<QAction*> actions;
    bool dirty = true;
};
