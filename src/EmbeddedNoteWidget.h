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

signals:
    void activated(int id);

protected:
    void mouseDoubleClickEvent(
        QMouseEvent *event) override;

private:
    QPushButton *favoriteButton;
    void updateFavoriteIcon();
};