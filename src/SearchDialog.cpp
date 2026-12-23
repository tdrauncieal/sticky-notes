#include "SearchDialog.h"
#include "SearchResultWidget.h"
#include "Markdown.h"

#include <QLineEdit>
#include <QHash>
#include <QTextDocument>
#include <QListWidget>
#include <QListWidgetItem>
#include <QVBoxLayout>

SearchDialog::SearchDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Search notes"));

    resize(500, 400);

    searchEdit = new QLineEdit(this);
    searchEdit->setPlaceholderText(
        tr("Search titles and content..."));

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
    const std::vector<NoteData>& notes)
{
    m_notes = notes;

    filter();
}

void SearchDialog::filter()
{
    results->clear();

    QString pattern =
        searchEdit->text().trimmed();

    QHash<int, QString> parents;
    for (const auto& note : m_notes) {
        if (!note.parentId) {
            const QString title = note.title.trimmed();
            parents.insert(note.id, title.isEmpty() ? tr("Note #%1").arg(note.id) : title);
        }
    }

    for (const auto& note : m_notes)
    {
        if (!note.matches(pattern))
            continue;

        QString title =
            note.title.trimmed();

        if (title.isEmpty())
            title = tr("(Untitled)");

        if (note.parentId)
            title = parents.value(note.parentId) + " › " + title;

        QString preview = Markdown::plainText(note.text).simplified();

        if (preview.length() > 80)
        {
            preview =
                preview.left(77)
                + "...";
        }

        auto *item =
            new QListWidgetItem;

        auto *widget =
            new SearchResultWidget(
                title,
                preview,
                note.color);

        item->setSizeHint(widget->sizeHint());
        item->setData(
            Qt::UserRole,
            note.id);

        if (!preview.isEmpty())
        {
            item->setToolTip(Qt::convertFromPlainText(preview));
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