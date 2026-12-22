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
        int id,
        QWidget *parent = nullptr);
    void setText(const QString& text) override;
    void setFavorite(bool value) override;

signals:
    void activated(int id);

protected:
    void save() override;
    void mouseDoubleClickEvent(
        QMouseEvent *event) override;

private:
    QPushButton *favoriteButton;
    void updateFavoriteIcon();
};