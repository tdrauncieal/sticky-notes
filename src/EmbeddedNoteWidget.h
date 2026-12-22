#pragma once

#include "NoteView.h"
class NoteWidget;
class QPushButton;

constexpr int PREVIEW_LINES = 3;

class EmbeddedNoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit EmbeddedNoteWidget(
        NoteModel& model,
        QWidget *parent = nullptr);
    void updatePreview();
    void setGroupInfo(int count, int matches, bool searching);
    bool isExpanded() const { return expanded; }
    void setBranch(bool last);

signals:
    void expansionChanged();
    void taskClicked(int blockNumber);
    void activated(int id);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(
        QMouseEvent *event) override;

private:
    QPushButton *groupButton;
    bool expanded = true;
    bool lastChild = false;
    QPushButton *favoriteButton;
    void updateFavoriteIcon();
};