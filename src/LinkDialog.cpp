#include "LinkDialog.h"
#include "LinkHandler.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QComboBox>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>

LinkDialog::LinkDialog(QWidget* parent, const QString& label, const QString& target, bool editing,
                       const QList<NoteTarget>& notes)
    : QDialog(parent), description(new QLineEdit(label, this)), address(new QLineEdit(target, this))
{
    setWindowTitle(editing ? "Edit hyperlink" : "Insert hyperlink");
    setMinimumWidth(390);
    setStyleSheet(R"(
        QWidget { background: palette(window); color: palette(window-text); }
        QComboBox, QListWidget { background: palette(base); color: palette(text);
                                 border: 1px solid palette(mid); border-radius: 4px; padding: 4px; }
        QListWidget::item { padding: 5px; }
        QListWidget::item:selected { background: palette(highlight); color: palette(highlighted-text); }
        QLineEdit { background: palette(base); color: palette(text);
                    border: 1px solid palette(mid); border-radius: 4px; padding: 6px; font-weight: normal; }
        QLineEdit:focus { border-color: palette(highlight); }
        QPushButton { background: palette(button); color: palette(button-text);
                      border: 1px solid palette(mid); border-radius: 4px; padding: 5px 14px; }
        QPushButton:hover { background: palette(midlight); }
        QPushButton:disabled { color: palette(mid); }
    )");
    description->setObjectName("linkLabel");
    address->setObjectName("linkTarget");
    description->setPlaceholderText("Leave blank to display the address");
    address->setPlaceholderText("https://example.com");
    auto* layout = new QFormLayout(this);
    type = new QComboBox(this);
    type->setObjectName("linkType");
    type->addItems({"Web page", "Existing note"});
    const bool internal = LinkHandler::internal(target);
    type->setCurrentIndex(internal ? 1 : 0);
    layout->addRow("Type", type);
    layout->addRow("Text", description);
    auto* webLabel = new QLabel("Address", this);
    layout->addRow(webLabel, address);
    auto* filter = new QLineEdit(this);
    filter->setObjectName("noteFilter");
    filter->setPlaceholderText("Search titles and content…");
    layout->addRow(filter);
    destinations = new QListWidget(this);
    destinations->setObjectName("noteTargets");
    destinations->setMinimumHeight(145);
    layout->addRow(destinations);
    int current = -1;
    for (const auto& note : notes) {
        auto* item = new QListWidgetItem(note.display, destinations);
        item->setData(Qt::UserRole, note.address);
        item->setData(Qt::UserRole + 1, note.title);
        item->setData(Qt::UserRole + 2, note.search);
        if (note.address == target)
            current = destinations->row(item);
    }
    if (internal)
        address->clear();
    destinations->setCurrentRow(current);
    if (target.startsWith("note-title:"))
        filter->setText(target.mid(11));
    auto* hint = new QLabel("Enter a valid HTTP or HTTPS address without credentials.", this);
    layout->addRow(hint);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Cancel)->setText("Cancel");
    auto* ok = buttons->button(QDialogButtonBox::Ok);
    ok->setText("OK");
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto validate = [this, ok, hint] {
        const bool web = type->currentIndex() == 0;
        const auto* item = destinations->currentItem();
        const bool valid = web ? LinkHandler::valid(address->text().trimmed())
                               : item && !item->isHidden();
        ok->setEnabled(valid);
        hint->setText(web ? "Enter a valid HTTP or HTTPS address without credentials."
                          : destinations->count() ? "Choose a note from the list."
                                                  : "There are no other notes in this database.");
        hint->setVisible(!valid);
    };
    auto updateType = [this, webLabel, filter, validate] {
        const bool web = type->currentIndex() == 0;
        webLabel->setVisible(web);
        address->setVisible(web);
        filter->setVisible(!web);
        destinations->setVisible(!web);
        description->setPlaceholderText(web ? "Use the address" : "Use the note title");
        validate();
        adjustSize();
        if (!web)
            filter->setFocus();
    };
    auto search = [this, filter, validate] {
        int first = -1;
        int matches = 0;
        const auto query = filter->text().trimmed();
        for (int i = 0; i < destinations->count(); ++i) {
            auto* item = destinations->item(i);
            const bool match = item->data(Qt::UserRole + 2).toString().contains(query, Qt::CaseInsensitive);
            item->setHidden(!match);
            if (match)
                ++matches;
            if (first < 0 && match)
                first = i;
        }
        if (destinations->currentItem() && destinations->currentItem()->isHidden())
            destinations->setCurrentRow(-1);
        if (!query.isEmpty() && matches == 1 && !destinations->currentItem())
            destinations->setCurrentRow(first);
        validate();
    };
    connect(filter, &QLineEdit::textChanged, this, search);
    connect(destinations, &QListWidget::currentRowChanged, this, validate);
    connect(destinations, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
    connect(type, &QComboBox::currentIndexChanged, this, updateType);
    connect(address, &QLineEdit::textChanged, this, validate);
    search();
    updateType();
    auto* focus = internal ? filter : label.isEmpty() && !target.isEmpty() ? description : address;
    focus->setFocus();
    focus->selectAll();
}

QString LinkDialog::markdown() const
{
    QString label = description->text().trimmed();
    if (type->currentIndex() == 1) {
        const auto* note = destinations->currentItem();
        if (!note || note->isHidden())
            return {};
        if (label.isEmpty())
            label = note->data(Qt::UserRole + 1).toString();
        return LinkHandler::markdown(label, note->data(Qt::UserRole).toString());
    }
    const auto target = address->text().trimmed();
    if (label.isEmpty() || label == target) {
        if (LinkHandler::parseAt(target, 0).target == target)
            return target;
        label = target;
    }
    return LinkHandler::markdown(label, target);
}
