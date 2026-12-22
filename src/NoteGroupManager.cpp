#include "NoteGroupManager.h"
#include "NoteWidget.h"

#include <QMenu>
#include <QSet>
#include <QMessageBox>

void NoteGroupManager::add(NoteModel* model, NoteWidget* window)
{
    const int id = window->id();
    entries.insert(id, {model, window});
    connect(model, &NoteModel::rollChanged, this, &NoteGroupManager::sync);
    connect(window, &NoteWidget::hideRequested, this, [this, model] {
        model->setVisibility(false, model->data().childrenVisible);
        sync();
    });
    connect(window, &NoteWidget::toggleGroupRequested, this, [this, id] { toggle(id); });
    connect(window, &NoteWidget::groupMenuRequested, this, [this, id](QMenu* menu) {
        populateMenu(id, menu);
    });
}

void NoteGroupManager::remove(int id)
{
    entries.remove(id);
    // SQLite has already detached the children via ON DELETE SET NULL.
    for (const auto& item : entries)
        if (item.model->data().parentId == id)
            item.model->note.parentId = 0;
    sync();
}

bool NoteGroupManager::canLink(int child, int parent) const
{
    if (!window(child) || !window(parent) || child == parent ||
        window(child)->data().parentId || window(parent)->data().parentId)
        return false;
    for (const auto& item : entries)
        if (item.model->data().parentId == child)
            return false;
    return true;
}

bool NoteGroupManager::setParent(int child, int parent)
{
    if (!window(child) || (parent && !canLink(child, parent)))
        return false;
    if (!Database::instance().setParent(child, parent))
        return false;
    entries[child].model->note.parentId = parent;
    sync();
    emit hierarchyChanged();
    return true;
}

void NoteGroupManager::sync()
{
    QMap<int, int> counts;
    QSet<int> withVisibleChildren;
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        if (data.parentId) {
            ++counts[data.parentId];
            if (data.visible)
                withVisibleChildren.insert(data.parentId);
        }
    }

    for (const auto& item : entries) {
        const auto& data = item.model->data();
        bool visible = data.visible;
        if (auto* parent = window(data.parentId)) {
            const auto& root = parent->data();
            visible = visible && root.visible && !root.rolledUp && root.childrenVisible;
        }
        const bool expanded = data.childrenVisible && !data.rolledUp && withVisibleChildren.contains(data.id);
        item.window->setGroupButton(counts.value(data.id), expanded);
        if (item.window->isVisible() != visible)
            item.window->setVisible(visible);
    }
}

void NoteGroupManager::toggle(int id)
{
    auto* root = entries.value(id).model;
    if (!root)
        return;
    bool anySelected = false;
    for (const auto& item : entries)
        if (item.model->data().parentId == id && item.model->data().visible)
            anySelected = true;

    // Only an explicit group click can reopen individually closed children.
    if (!anySelected) {
        for (const auto& item : entries)
            if (item.model->data().parentId == id)
                item.model->setVisibility(true, item.model->data().childrenVisible);
    }
    const bool show = !anySelected || root->data().rolledUp || !root->data().childrenVisible;
    root->setVisibility(true, show);
    if (show)
        window(id)->setRolledUp(false);
    sync();
}

void NoteGroupManager::activate(int id)
{
    auto* target = entries.value(id).model;
    if (!target)
        return;
    if (const int parent = target->data().parentId) {
        entries[parent].model->setVisibility(true, true);
        window(parent)->setRolledUp(false);
    }
    target->setVisibility(true, target->data().childrenVisible);
    sync();
    window(id)->raise();
    window(id)->activateWindow();
}

void NoteGroupManager::setAllVisible(bool visible)
{
    // Hide only roots so a round trip preserves manually hidden children.
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        if (!data.parentId)
            item.model->setVisibility(visible, data.childrenVisible);
    }
    sync();
}

static QString noteLabel(const NoteData& data)
{
    QString label = data.title.trimmed();
    if (label.isEmpty())
        label = data.text.simplified().left(45);
    if (label.isEmpty())
        label = "(Untitled)";
    return QString("%1 · #%2").arg(label.replace("&", "&&")).arg(data.id);
}

void NoteGroupManager::populateMenu(int id, QMenu* menu)
{
    auto change = [this, id](int child, int parent) {
        if (!setParent(child, parent))
            QMessageBox::warning(window(id), "Subnotes", "Could not change the link.");
    };
    if (int parent = window(id)->data().parentId) {
        menu->addAction("Show parent note", this, [this, parent] { activate(parent); });
        menu->addAction("Unlink from parent", this, [change, id] { change(id, 0); });
        return;
    }

    menu->addAction("New subnote", this, [this, id] { emit createChild(id); });
    auto* link = menu->addMenu("Link existing note");
    QMenu* manage = nullptr;
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        const int child = data.id;
        if (data.parentId == id) {
            if (!manage)
                manage = menu->addMenu("Manage subnotes");
            auto* sub = manage->addMenu(noteLabel(data));
            sub->addAction("Show", this, [this, child] { activate(child); });
            sub->addAction("Unlink", this, [change, child] { change(child, 0); });
        } else if (canLink(child, id)) {
            link->addAction(noteLabel(data), this, [change, child, id] { change(child, id); });
        }
    }
    if (link->isEmpty())
        link->addAction("No notes available")->setEnabled(false);
}
