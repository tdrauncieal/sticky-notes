#pragma once

#include <QList>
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
    void setAllVisible(bool visible);
    bool setParent(int child, int parent);
    NoteWidget* window(int id) const { return entries.value(id).window; }

signals:
    void hierarchyChanged();
    void createChild(int parentId);

private:
    struct Item {
        NoteModel* model = nullptr;
        NoteWidget* window = nullptr;
    };
    QMap<int, Item> entries;
    // Bottom to top, including hidden notes so they keep their place.
    QList<int> stackingOrder;
    bool restoring = false;
    QTimer pendingRestore;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void rememberActivation(int id);
    void restoreStack();
    bool canLink(int child, int parent) const;
    void toggle(int id);
    void populateMenu(int id, QMenu* menu);
};
