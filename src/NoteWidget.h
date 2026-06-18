#pragma once

#include <QWidget>
#include <QPoint>
#include <QSize>

class QTextEdit;
class QWidget;
class QLabel;
class QLineEdit;
class NoteWidget : public QWidget
{
    Q_OBJECT

public:
    explicit NoteWidget(int id);
    void setText(const QString& text);
    void setColor(const QString& color);
    void setTitle(const QString& title);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void save();
    void deleteNote();

private:
    int m_id;

    QLineEdit *titleEdit;
    bool editingTitle = false;

    QTextEdit *editor;
    QWidget *handle;

    QLabel *resizeHandle;
    QLabel *cornerSpacer;

    QPoint dragPosition;
    bool dragging = false;

    bool resizing = false;
    QPoint resizeStartPos;
    QSize resizeStartSize;

    QString currentColor = "#FFF59D";
};
