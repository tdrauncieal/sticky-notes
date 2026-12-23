#pragma once

#include "NoteView.h"
class NoteGroupManager;
class QPushButton;

constexpr int PREVIEW_LINES = 3;

class EmbeddedNoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit EmbeddedNoteWidget(
        NoteModel& model,
        QWidget *parent = nullptr, NoteGroupManager* groups = nullptr);
    void updatePreview();
    void setGroupInfo(int count, int matches, bool searching);
    bool isExpanded() const { return expanded; }
    void setBranch(bool last);

signals:
    void expansionChanged();
    void taskClicked(int blockNumber);
    void activated(int id);

protected:
    void mouseMoveEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(
        QMouseEvent *event) override;

private:
    NoteGroupManager* groups;
    QPushButton *groupButton;
    bool expanded = true;
    bool lastChild = false;
    QPushButton *favoriteButton;
    void updateFavoriteIcon();
};