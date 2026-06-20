#include "SearchDialog.h"
#include "NoteWidget.h"
#include "SearchResultWidget.h"

#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QVBoxLayout>

SearchDialog::SearchDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Search notes");

    resize(500, 400);

    searchEdit = new QLineEdit(this);
    searchEdit->setPlaceholderText(
        "Search titles and content...");

    results = new QListWidget(this);

    auto *layout =
        new QVBoxLayout(this);

    layout->addWidget(searchEdit);
    layout->addWidget(results);

    connect(searchEdit,
            &QLineEdit::textChanged,
            this,
            &SearchDialog::filter);

    connect(results,
            &QListWidget::itemDoubleClicked,
            this,
            &SearchDialog::itemActivated);

    connect(results,
            &QListWidget::itemActivated,
            this,
            &SearchDialog::itemActivated);

    searchEdit->setFocus();
}

void SearchDialog::setNotes(
    const std::vector<NoteWidget*>& notes)
{
    m_notes = notes;

    filter();
}

void SearchDialog::filter()
{
    results->clear();

    QString pattern =
        searchEdit->text().trimmed();

    for (auto *note : m_notes)
    {
        if (!note)
            continue;

        bool match = pattern.isEmpty();

        if (!match)
        {
            match =
                note->title().contains(
                    pattern,
                    Qt::CaseInsensitive)
                ||
                note->text().contains(
                    pattern,
                    Qt::CaseInsensitive);
        }

        if (!match)
            continue;

        QString title =
            note->title().trimmed();

        if (title.isEmpty())
            title = "(Untitled)";

        QString preview =
            note->text()
                .simplified();

        if (preview.length() > 80)
        {
            preview =
                preview.left(77)
                + "...";
        }

        if (title.isEmpty())
            title = "(Untitled)";

        QString text =
            note->previewText();

        auto *item =
            new QListWidgetItem;

        auto *widget =
            new SearchResultWidget(
                title,
                note->previewText(),
                note->color());

        item->setSizeHint(widget->sizeHint());
        item->setData(
            Qt::UserRole,
            note->id());

        if (!preview.isEmpty())
        {
            item->setToolTip(preview);
        }

        results->addItem(item);

        results->setItemWidget(
            item,
            widget);
    }
}

void SearchDialog::itemActivated(
    QListWidgetItem *item)
{
    if (!item)
        return;

    emit noteActivated(
        item->data(
            Qt::UserRole).toInt());

    accept();
}