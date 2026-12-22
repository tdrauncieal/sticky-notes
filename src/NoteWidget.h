#pragma once
#include "NoteView.h"

#include <QWidget>
#include <QPoint>
#include <QSize>

class QTextEdit;
class QWidget;
class QLabel;
class QLineEdit;
class NoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit NoteWidget(NoteModel& model);
    bool save() { return model.save(); }

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void updateColorTheme() override;
    void saveGeometry();

private:
    bool handleTitleEvent(QEvent *event);
    bool handleDragEvent(QEvent *event);
    bool handleResizeEvent(QEvent *event);
    QAction* addAction(
        QMenu &menu,
        const QString &text,
        std::function<void()> handler);
    void addNoteActions(QMenu& menu);

private:
    QLabel *resizeHandle;
    QLabel *cornerSpacer;

    QPoint dragPosition;
    bool dragging = false;

    bool resizing = false;
    QPoint resizeStartPos;
    QSize resizeStartSize;
};
