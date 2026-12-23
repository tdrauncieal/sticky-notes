#include "NoteModel.h"

NoteModel::NoteModel(const NoteData& initial, QObject* parent)
    : QObject(parent), note(initial)
{
    timer.setInterval(3000);
    connect(&timer, &QTimer::timeout, this, &NoteModel::save);
}

void NoteModel::edit(const QString& title, const QString& text)
{
    if (note.title == title && note.text == text)
        return;

    const bool renamed = note.title != title;
    note.title = title;
    note.text = text;
    dirty = true;
    if (!timer.isActive() && !removed)
        timer.start();
    if (renamed)
        emit titleChanged();
    emit contentChanged();
}

void NoteModel::setColor(const QString& color)
{
    // Re-selecting the current color also sets the default for new notes.
    emit colorSelected(color);
    if (note.color == color)
        return;
    note.color = color;
    dirty = true;
    emit colorChanged();
    save();
}

void NoteModel::setFavorite(bool favorite)
{
    if (note.favorite == favorite)
        return;
    note.favorite = favorite;
    dirty = true;
    emit favoriteChanged();
    save();
}

void NoteModel::setGeometry(const QRect& rect, bool rolledUp)
{
    note.x = rect.x();
    note.y = rect.y();
    note.width = rect.width();
    note.height = rect.height();
    const bool changed = note.rolledUp != rolledUp;
    note.rolledUp = rolledUp;
    if (changed)
        emit rollChanged();
    geometryDirty = true;
    save();
}

void NoteModel::setVisibility(bool visible, bool childrenVisible)
{
    if (note.visible == visible && note.childrenVisible == childrenVisible)
        return;
    note.visible = visible;
    note.childrenVisible = childrenVisible;
    geometryDirty = true;
    save();
}

bool NoteModel::save()
{
    if (removed)
        return true;

    auto& db = Database::instance();
    if (dirty && db.saveContent(note))
        dirty = false;
    if (geometryDirty && db.saveGeometry(note))
        geometryDirty = false;

    if (dirty || geometryDirty) {
        timer.start();
        if (!reported) {
            reported = true;
            emit saveFailed();
        }
        return false;
    }
    timer.stop();
    reported = false;
    return true;
}

bool NoteModel::remove()
{
    if (removed || !Database::instance().deleteNote(note.id))
        return false;

    removed = true;
    timer.stop();
    return true;
}
