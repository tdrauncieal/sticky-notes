#include "NoteGroupManager.h"
#include "NoteWidget.h"
#include "Markdown.h"

#include <QApplication>
#include <QAbstractButton>
#include <QEvent>
#include <QMenu>
#include <QSet>
#include <QMessageBox>

NoteGroupManager::NoteGroupManager(QObject* parent)
    : QObject(parent)
{
    qApp->installEventFilter(this);
    pendingTargets.setSingleShot(true);
    connect(&pendingTargets, &QTimer::timeout, this, &NoteGroupManager::targetsChanged);
    pendingRestore.setSingleShot(true);
    connect(&pendingRestore, &QTimer::timeout, this, &NoteGroupManager::restoreStack);
}

void NoteGroupManager::add(NoteModel* model, NoteWidget* window)
{
    const int id = window->id();
    entries.insert(id, {model, window});
    linkIds.insert(address(id), id);
    pendingTargets.start(0);
    connect(model, &NoteModel::titleChanged, this, [this] { pendingTargets.start(0); });
    stackingOrder.append(id);
    window->setAttribute(Qt::WA_ShowWithoutActivating);
    connect(model, &NoteModel::rollChanged, this, &NoteGroupManager::sync);
    connect(window, &NoteWidget::hideRequested, this, [this, model] {
        model->setVisibility(false, model->data().childrenVisible);
        sync();
    });
    connect(window, &NoteWidget::groupRaiseRequested, this, [this, id] { raiseGroup(id, false); });
    connect(window, &NoteWidget::toggleGroupRequested, this, [this, id] { toggle(id); });
    connect(window, &NoteWidget::groupMenuRequested, this, [this, id](QMenu* menu) {
        populateMenu(id, menu);
    });
}

void NoteGroupManager::remove(int id)
{
    stackingOrder.removeOne(id);
    linkIds.remove(address(id));
    entries.remove(id);
    emit targetsChanged();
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
        raiseGroup(parent, false);
    emit hierarchyChanged();
    return true;
}

bool NoteGroupManager::eventFilter(QObject* watched, QEvent* event)
{
    // Only user input and explicit activation should change the saved order.
    // Showing or raising windows also generates activation and Z-order events.
    if (event->type() != QEvent::MouseButtonPress)
        return false;

    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget)
        return false;
    auto* note = qobject_cast<NoteWidget*>(widget->window());
    if (!note || !note->isVisible() || window(note->id()) != note)
        return false;

    // Buttons emit their own actions, including keyboard activation.
    if (!qobject_cast<QAbstractButton*>(widget))
        raiseGroup(note->id(), true);
    return false;
}

void NoteGroupManager::raiseGroup(int id, bool selectNote)
{
    const auto rootOf = [this](int noteId) {
        const int parent = window(noteId)->data().parentId;
        return parent ? parent : noteId;
    };
    const int root = rootOf(id);
    QList<int> group;
    stackingOrder.removeIf([&](int other) {
        if (rootOf(other) != root)
            return false;
        if (other != root && (!selectNote || other != id))
            group.append(other);
        return true;
    });
    // Reveal all siblings above their parent, in their previous relative
    // order. Only explicitly selecting the parent puts it above the group.
    if (!selectNote || id != root)
        group.prepend(root);
    if (selectNote)
        group.append(id);
    stackingOrder.append(group);

    // Keep hidden siblings in the same layer for the next expand/show.
    for (int member : group)
        if (window(member)->isVisible())
            window(member)->raise();
}

void NoteGroupManager::restoreStack()
{
    for (int id : stackingOrder)
        if (window(id)->isVisible())
            window(id)->raise();
}

void NoteGroupManager::sync()
{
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
    raiseGroup(id, false);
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
    raiseGroup(id, true);
    window(id)->activateWindow();
}

QList<NoteTarget> NoteGroupManager::targets(int excludeId) const
{
    QList<NoteTarget> result;
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        if (data.id == excludeId)
            continue;
        QString title = data.title.trimmed();
        const auto plain = Markdown::plainText(data.text);
        const auto preview = plain.simplified().left(50);
        if (title.isEmpty())
            title = preview.isEmpty() ? tr("Note #%1").arg(data.id) : preview;
        QString display = title + " · #" + QString::number(data.id);
        if (!preview.isEmpty() && title != preview)
            display += " — " + preview;
        result.append({"note://" + data.uuid, title, display, display + "\n" + plain});
    }
    return result;
}

QString NoteGroupManager::address(int id) const
{
    return entries.contains(id) ? "note://" + entries.value(id).model->data().uuid : QString();
}

int NoteGroupManager::resolve(const QString& address) const
{
    if (!address.startsWith("note-title:"))
        return linkIds.value(address);
    const auto title = address.mid(11);
    int found = 0;
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        if (data.title.trimmed().compare(title, Qt::CaseInsensitive) == 0) {
            if (found)
                return 0; // Never guess between identical titles.
            found = data.id;
        }
    }
    return found;
}

void NoteGroupManager::follow(int id)
{
    if (auto* note = window(id)) {
        note->setRolledUp(false);
        activate(id);
    }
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
        label = QCoreApplication::translate("NoteGroupManager", "(Untitled)");
    return QString("%1 · #%2").arg(label.replace("&", "&&")).arg(data.id);
}

void NoteGroupManager::populateMenu(int id, QMenu* menu)
{
    auto change = [this, id](int child, int parent) {
        if (!setParent(child, parent))
            QMessageBox::warning(window(id), tr("Subnotes"), tr("Could not change the link."));
    };
    if (int parent = window(id)->data().parentId) {
        menu->addAction(tr("Show parent note"), this, [this, parent] { activate(parent); });
        menu->addAction(tr("Unlink from parent"), this, [change, id] { change(id, 0); });
        return;
    }

    menu->addAction(tr("New subnote"), this, [this, id] { emit createChild(id); });
    auto* link = menu->addMenu(tr("Link existing note"));
    QMenu* manage = nullptr;
    QAction* front = nullptr;
    for (const auto& item : entries) {
        const auto& data = item.model->data();
        const int child = data.id;
        if (data.parentId == id) {
            if (!manage) {
                front = menu->addAction(tr("Bring subnotes to front"), this, [this, id] {
                    raiseGroup(id, false);
                });
                front->setObjectName("raiseSubnotes");
                front->setEnabled(false);
                manage = menu->addMenu(tr("Manage subnotes"));
            }
            if (item.window->isVisible())
                front->setEnabled(true);
            auto* sub = manage->addMenu(noteLabel(data));
            sub->addAction(tr("Show"), this, [this, child] { activate(child); });
            sub->addAction(tr("Unlink"), this, [change, child] { change(child, 0); });
        } else if (canLink(child, id)) {
            link->addAction(noteLabel(data), this, [change, child, id] { change(child, id); });
        }
    }
    if (link->isEmpty())
        link->addAction(tr("No notes available"))->setEnabled(false);
}
