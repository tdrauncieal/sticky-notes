#pragma once

#include "LinkHandler.h"
#include <QList>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QTimer>

class NoteWidget;
class NoteModel;
class QMenu;

class NoteGroupManager : public QObject
{
    Q_OBJECT
public:
    explicit NoteGroupManager(QObject* parent = nullptr);
    void add(NoteModel* model, NoteWidget* window);
    void remove(int id);
    void sync();
    void activate(int id);
    QList<NoteTarget> targets(int excludeId = 0) const;
    QString address(int id) const;
    int resolve(const QString& address) const;
    void follow(int id);
    void setAllVisible(bool visible);
    bool setParent(int child, int parent);
    NoteWidget* window(int id) const { return entries.value(id).window; }

signals:
    void hierarchyChanged();
    void targetsChanged();
    void createChild(int parentId);

private:
    struct Item {
        NoteModel* model = nullptr;
        NoteWidget* window = nullptr;
    };
    QMap<int, Item> entries;
    QHash<QString, int> linkIds;
    QTimer pendingTargets;
    // Bottom to top, including hidden notes so they keep their place.
    QList<int> stackingOrder;
    QTimer pendingRestore;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void raiseGroup(int id, bool selectNote);
    void restoreStack();
    bool canLink(int child, int parent) const;
    void toggle(int id);
    void populateMenu(int id, QMenu* menu);
};
