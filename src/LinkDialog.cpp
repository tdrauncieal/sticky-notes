#include "LinkDialog.h"
#include "LinkHandler.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QUrl>
#include <QLabel>
#include <QComboBox>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>

namespace {
enum Kind { Web, Note, File, Folder };

QString localAddress(const QString& path)
{
    return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded())
        .replace("(", "%28").replace(")", "%29");
}
}

LinkDialog::LinkDialog(QWidget* parent, const QString& label, const QString& target, bool editing,
                       const QList<NoteTarget>& notes)
    : QDialog(parent), description(new QLineEdit(label, this)), address(new QLineEdit(target, this))
{
    setWindowTitle(editing ? tr("Edit hyperlink") : tr("Insert hyperlink"));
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
    description->setPlaceholderText(tr("Leave blank to display the address"));
    address->setPlaceholderText("https://example.com");
    auto* layout = new QFormLayout(this);
    type = new QComboBox(this);
    type->setObjectName("linkType");
    type->addItems({tr("Web page"), tr("Existing note"), tr("Local file"), tr("Local folder")});
    const bool internal = LinkHandler::internal(target);
    const auto path = LinkHandler::localPath(target);
    if (!path.isEmpty())
        address->setText(path);
    type->setCurrentIndex(internal ? Note : path.isEmpty() ? Web :
                          QFileInfo(path).isDir() || path.endsWith('/') ? Folder : File);
    layout->addRow(tr("Type"), type);
    layout->addRow(tr("Text"), description);
    auto* webLabel = new QLabel(tr("Address"), this);
    auto* browse = new QPushButton(tr("Browse…"), this);
    browse->setAutoDefault(false);
    auto* row = new QHBoxLayout;
    row->addWidget(address);
    row->addWidget(browse);
    layout->addRow(webLabel, row);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString initial = QDir::isAbsolutePath(address->text()) ? address->text() : QString();
        const auto selected = type->currentIndex() == Folder
            ? QFileDialog::getExistingDirectory(this, tr("Choose a folder"), initial)
            : QFileDialog::getOpenFileName(this, tr("Choose a file"), initial);
        if (!selected.isEmpty())
            address->setText(selected);
    });
    auto* filter = new QLineEdit(this);
    filter->setObjectName("noteFilter");
    filter->setPlaceholderText(tr("Search titles and content…"));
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
    auto* hint = new QLabel(tr("Enter a valid HTTP or HTTPS address without credentials."), this);
    layout->addRow(hint);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    auto* ok = buttons->button(QDialogButtonBox::Ok);
    ok->setText(tr("OK"));
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto validate = [this, ok, hint] {
        const auto kind = type->currentIndex();
        if (kind == File || kind == Folder) {
            const auto path = address->text();
            QString error;
            if (!QDir::isAbsolutePath(path) || LinkHandler::localPath(localAddress(path)) != path)
                error = tr("Choose an absolute local path.");
            else {
                error = LinkHandler::localError(path);
                if (error.isEmpty() && QFileInfo(path).isDir() != (kind == Folder))
                    error = kind == Folder ? tr("Choose a folder.") : tr("Choose a file.");
            }
            ok->setEnabled(error.isEmpty());
            hint->setText(error);
            hint->setVisible(!error.isEmpty());
            return;
        }
        const bool web = kind == Web;
        const auto* item = destinations->currentItem();
        const bool valid = web ? LinkHandler::valid(address->text().trimmed())
                               : item && !item->isHidden();
        ok->setEnabled(valid);
        hint->setText(web ? tr("Enter a valid HTTP or HTTPS address without credentials.")
                          : destinations->count() ? tr("Choose a note from the list.")
                                                  : tr("There are no other notes in this database."));
        hint->setVisible(!valid);
    };
    auto updateType = [this, webLabel, browse, filter, validate] {
        const bool note = type->currentIndex() == Note;
        const bool local = type->currentIndex() == File || type->currentIndex() == Folder;
        webLabel->setText(local ? tr("Path") : tr("Address"));
        webLabel->setVisible(!note);
        address->setVisible(!note);
        address->setPlaceholderText(local ? tr("Absolute path") : "https://example.com");
        browse->setVisible(local);
        filter->setVisible(note);
        destinations->setVisible(note);
        description->setPlaceholderText(local ? tr("Use the name") :
                                        note ? tr("Use the note title") : tr("Use the address"));
        validate();
        adjustSize();
        if (note)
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
    if (type->currentIndex() == File || type->currentIndex() == Folder) {
        QString path = address->text();
        if (label.isEmpty()) {
            label = QFileInfo(QDir::cleanPath(path)).fileName();
            if (label.isEmpty())
                label = path;
        }
        if (type->currentIndex() == Folder && !path.endsWith('/'))
            path += '/';
        return LinkHandler::markdown(label, localAddress(path));
    }
    if (type->currentIndex() == Note) {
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
