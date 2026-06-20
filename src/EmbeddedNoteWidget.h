#pragma once

#include "NoteView.h"

class EmbeddedNoteWidget : public NoteView
{
    Q_OBJECT

public:
    explicit EmbeddedNoteWidget(
        int id,
        QWidget *parent = nullptr);
};