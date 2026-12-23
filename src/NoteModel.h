#pragma once

#include "Database.h"
#include <QTimer>
#include <QRect>

class NoteModel : public QObject
{
    Q_OBJECT
public:
    NoteModel(const NoteData& initial, QObject* parent);
    const NoteData& data() const { return note; }
    void edit(const QString& title, const QString& text);
    void setColor(const QString& color);
    void setFavorite(bool favorite);
    void setGeometry(const QRect& rect, bool rolledUp);
    void setVisibility(bool visible, bool childrenVisible);
    bool save();
    bool remove();

signals:
    void contentChanged();
    void titleChanged();
    void colorSelected(const QString& color);
    void colorChanged();
    void favoriteChanged();
    void rollChanged();
    void saveFailed();

private:
    friend class NoteGroupManager;
    NoteData note;
    QTimer timer;
    bool dirty = false;
    bool geometryDirty = false;
    bool removed = false;
    bool reported = false;
};
