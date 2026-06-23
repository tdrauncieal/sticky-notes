#pragma once

#include "NoteView.h"
class NoteWidget;
constexpr int PREVIEW_LINES = 3;
class EmbeddedNoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit EmbeddedNoteWidget(
        int id,
        QWidget *parent = nullptr);
    void setText(const QString& text) override;

protected:
    void save() override;
};