#include "NoteGroupManager.h"
#include "NoteWidget.h"

#include <QApplication>
#include <QEvent>
#include <QScopedValueRollback>
#include <QMenu>
#include <QSet>
#include <QMessageBox>

NoteGroupManager::NoteGroupManager(QObject* parent)
    : QObject(parent)
{
    qApp->installEventFilter(this);
    pendingRestore.setSingleShot(true);
    connect(&pendingRestore, &QTimer::timeout, this, &NoteGroupManager::restoreStack);
}

void NoteGroupManager::add(NoteModel* model, NoteWidget* window)
{
    const int id = window->id();
    entries.insert(id, {model, window});
    stackingOrder.append(id);
    window->setAttribute(Qt::WA_ShowWithoutActivating);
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
    stackingOrder.removeOne(id);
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
    if (parent)
        restoreStack();
    emit hierarchyChanged();
    return true;
}

bool NoteGroupManager::eventFilter(QObject* watched, QEvent* event)
{
    // WindowActivate is also posted when Qt maps hidden windows. Only
    // explicit raises and clicks (including clicks in the editor) imply intent.
    if (restoring || (event->type() != QEvent::MouseButtonPress &&
                      event->type() != QEvent::ZOrderChange))
        return false;

    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget)
        return false;
    const bool click = event->type() == QEvent::MouseButtonPress;
    auto* note = qobject_cast<NoteWidget*>(click ? widget->window() : widget);
    if (note && note->isVisible() && window(note->id()) == note) {
        rememberActivation(note->id());
    }
    return false;
}

void NoteGroupManager::rememberActivation(int id)
{
    // A parent brings its family forward without changing the sibling order.
    QScopedValueRollback guard(restoring, true);
    QList<int> children;
    stackingOrder.removeIf([&](int other) {
        if (other == id)
            return true;
        if (window(other)->data().parentId != id)
            return false;
        children.append(other);
        return true;
    });
    stackingOrder.append(id);
    stackingOrder.append(children);
    for (int child : children)
        if (window(child)->isVisible())
            window(child)->raise();
}

void NoteGroupManager::restoreStack()
{
    QScopedValueRollback guard(restoring, true);
    // A pre-existing note can be linked to a newer parent. Place that
    // parent below its first child without reordering unrelated siblings.
    QSet<int> placed;
    QList<int> ordered;
    for (int id : stackingOrder) {
        const int parent = window(id)->data().parentId;
        if (parent && !placed.contains(parent)) {
            ordered.append(parent);
            placed.insert(parent);
        }
        if (!placed.contains(id)) {
            ordered.append(id);
            placed.insert(id);
        }
    }
    stackingOrder = ordered;
    for (int id : stackingOrder)
        if (window(id)->isVisible())
            window(id)->raise();
}

void NoteGroupManager::sync()
{
    QScopedValueRollback guard(restoring, true);
    bool shown = false;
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
        if (item.window->isVisible() != visible) {
            item.window->setVisible(visible);
            shown |= visible;
        }
    }
    if (shown)
        pendingRestore.start(0);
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
