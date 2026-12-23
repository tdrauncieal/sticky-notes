#pragma once
#include "NoteView.h"

#include <QWidget>
#include <QPoint>
#include <QSize>

class MarkdownEditor;
class NoteGroupManager;
class QPushButton;
class QTextEdit;
class QWidget;
class QLabel;
class QLineEdit;
class NoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit NoteWidget(NoteModel& model, NoteGroupManager* groups = nullptr);
    void toggleTask(int blockNumber);
    void setRolledUp(bool rolledUp);
    void setGroupButton(int count, bool expanded);
    bool save() { return model.save(); }

signals:
    void groupMenuRequested(QMenu* menu);
    void toggleGroupRequested();
    void groupRaiseRequested();
    void hideRequested();
    void expandedSizeChanged(QSize size);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void updateColorTheme() override;
    void saveGeometry();

private:
    void applyRollState(bool rolledUp);
    bool handleTitleEvent(QEvent *event);
    bool handleDragEvent(QEvent *event);
    bool handleResizeEvent(QEvent *event);
    QAction* addAction(
        QMenu &menu,
        const QString &text,
        std::function<void()> handler);
    void addNoteActions(QMenu& menu);

private:
    MarkdownEditor* markdown;
    QPushButton *groupButton;
    QPushButton *rollButton;
    int expandedHeight = 0;
    QLabel *resizeHandle = nullptr;
    QLabel *cornerSpacer;

    QPoint dragPosition;
    bool dragging = false;

    bool resizing = false;
    QPoint resizeStartPos;
    QSize resizeStartSize;
};
