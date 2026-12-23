#include "MarkdownEditor.h"
#include "Markdown.h"
#include "LinkDialog.h"
#include "NoteGroupManager.h"
#include <QCompleter>
#include <QAbstractItemView>
#include <QStandardItemModel>
#include <QAbstractTextDocumentLayout>
#include <QToolTip>

#include <algorithm>
#include <QApplication>
#include <QClipboard>
#include <QFocusEvent>
#include <QMenu>
#include <QMessageBox>
#include <QTextBlock>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScrollBar>
#include <QSyntaxHighlighter>
#include <QTextEdit>

namespace {
class Highlighter : public QSyntaxHighlighter
{
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;

    void highlightBlock(const QString& text) override
    {
        const auto parsed = Markdown::parse(text);
        const auto& styles = parsed.styles;
        for (int i = 0; i < styles.size();) {
            int end = i + 1;
            while (end < styles.size() && styles[end] == styles[i])
                ++end;
            if (styles[i])
                setFormat(i, end - i, Markdown::format(styles[i]));
            i = end;
        }
        for (const auto& link : parsed.links) {
            auto visual = Markdown::format(styles[link.start] & ~Markdown::Marker);
            visual.merge(Markdown::linkFormat(link.target));
            setFormat(link.start, link.end - link.start, visual);
        }
    }
};

struct Command {
    const char* name;
    const char* marker;
    const char* shortcut;
};
constexpr Command commands[] = {
    {QT_TRANSLATE_NOOP("MarkdownEditor", "Bold"), "**", "Ctrl+B"}, {QT_TRANSLATE_NOOP("MarkdownEditor", "Italic"), "*", "Ctrl+I"},
    {QT_TRANSLATE_NOOP("MarkdownEditor", "Underline"), "__", "Ctrl+U"}, {QT_TRANSLATE_NOOP("MarkdownEditor", "Strikethrough"), "~~", "Ctrl+Shift+S"},
    {QT_TRANSLATE_NOOP("MarkdownEditor", "Highlight"), "==", "Ctrl+Shift+H"}, {QT_TRANSLATE_NOOP("MarkdownEditor", "Code"), "`", "Ctrl+E"},
    {QT_TRANSLATE_NOOP("MarkdownEditor", "Clear formatting"), "", "Ctrl+\\"}
};

}

MarkdownEditor::MarkdownEditor(QTextEdit* editor, NoteGroupManager* manager, int id)
    : QObject(editor), groups(manager), noteId(id), source(editor), reading(new QTextEdit(editor))
{
    source->setAcceptRichText(false);
    new Highlighter(source->document());
    reading->setObjectName("markdownReading");
    reading->setReadOnly(true);
    reading->setUndoRedoEnabled(false);
    reading->setFocusPolicy(Qt::ClickFocus);
    reading->setContextMenuPolicy(Qt::CustomContextMenu);
    reading->setGeometry(source->rect());
    source->viewport()->installEventFilter(this);
    reading->installEventFilter(this);
    reading->viewport()->installEventFilter(this);
    reading->viewport()->setMouseTracking(true);
    source->viewport()->setMouseTracking(true);
    if (groups) {
        completer = new QCompleter(this);
        completer->setWidget(source);
        completer->setModel(new QStandardItemModel(completer));
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setFilterMode(Qt::MatchContains);
        completer->popup()->setObjectName("noteCompletions");
        connect(completer, qOverload<const QModelIndex&>(&QCompleter::activated),
                this, [this](const QModelIndex& index) {
            insertTarget(index.data(Qt::UserRole).toString(), index.data(Qt::UserRole + 1).toString());
        });
        connect(groups, &NoteGroupManager::targetsChanged, this, [this] {
            if (!hasInternalLinks)
                return;
            dirty = true;
            if (!source->hasFocus())
                refresh();
        });
        connect(source, &QTextEdit::textChanged, this, &MarkdownEditor::suggestNotes);
        connect(source->document(), &QTextDocument::contentsChange, this,
                [this](int position, int, int added) {
            if (!added || !source->hasFocus() || source->document()->isRedoAvailable())
                return;
            if (added == 1 && source->document()->characterAt(position) != ']')
                return;
            if (added > 1 && !source->toPlainText().mid(position, added).contains(']'))
                return;
            // Resolve typed and pasted shorthand after QTextEdit has finished the edit.
            QTimer::singleShot(0, this, [this, position, added] {
                if (source->document()->isRedoAvailable())
                    return;
                const auto parsed = Markdown::parse(source->toPlainText());
                for (auto it = parsed.links.crbegin(); it != parsed.links.crend(); ++it) {
                    if (!it->shorthand || it->end <= position || it->start >= position + added)
                        continue;
                    const int id = groups->resolve(it->target);
                    if (!id || id == noteId)
                        continue;
                    QTextCursor cursor(source->document());
                    cursor.setPosition(it->start);
                    cursor.setPosition(it->end, QTextCursor::KeepAnchor);
                    cursor.joinPreviousEditBlock();
                    cursor.insertText(LinkHandler::markdown(it->label, groups->address(id)));
                    cursor.endEditBlock();
                }
            });
        });
    }
    source->installEventFilter(this);
    connect(reading, &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
        if (const auto link = linkAt(reading, pos)) {
            QMenu menu(source);
            linkActions(&menu, link);
            menu.exec(reading->viewport()->mapToGlobal(pos));
        } else {
            source->setFocus();
            emit source->customContextMenuRequested(pos);
        }
    });
    connect(source, &QTextEdit::textChanged, this, [this] {
        dirty = true;
        if (!source->hasFocus())
            refresh();
    });

    for (auto command : commands) {
        auto* action = new QAction(tr(command.name), source);
        action->setShortcut(QKeySequence(command.shortcut));
        action->setShortcutContext(Qt::WidgetShortcut);
        connect(action, &QAction::triggered, this, [this, command] { toggle(command.marker); });
        source->addAction(action);
        actions.append(action);
    }
    refresh();
}

void MarkdownEditor::refresh()
{
    const int scroll = reading->isHidden() ? source->verticalScrollBar()->value()
                                            : reading->verticalScrollBar()->value();
    if (dirty) {
        auto parsed = Markdown::parse(source->toPlainText());
        hasInternalLinks = std::any_of(parsed.links.cbegin(), parsed.links.cend(), [](const TextLink& link) {
            return LinkHandler::internal(link.target);
        });
        Markdown::render(reading->document(), parsed, groups);
        offsets = std::move(parsed.sourceOffsets);
        dirty = false;
    }
    reading->verticalScrollBar()->setValue(scroll);
    reading->show();
    reading->raise();
}

void MarkdownEditor::insertTarget(const QString& address, const QString& title)
{
    auto cursor = source->textCursor();
    if (completionStart < 0 || completionStart > cursor.position() ||
        !groups->resolve(address))
        return;
    const int start = completionStart;
    completionStart = -1;
    completer->popup()->hide();
    cursor.setPosition(start, QTextCursor::KeepAnchor);
    cursor.insertText(LinkHandler::markdown(title, address));
    source->setTextCursor(cursor);
}

void MarkdownEditor::suggestNotes()
{
    auto cursor = source->textCursor();
    const auto line = cursor.block().text().left(cursor.positionInBlock());
    const int start = line.lastIndexOf("[[");
    const QString query = start >= 0 ? line.mid(start + 2) : QString();
    if (!source->hasFocus() || cursor.hasSelection() || start < 0 ||
        query.contains(']') || query.contains('[') ||
        (start && line[start - 1] == '\\') || line.left(start).count('`') % 2) {
        completionStart = -1;
        completer->popup()->hide();
        return;
    }

    const int absoluteStart = cursor.block().position() + start;
    if (completionStart != absoluteStart) {
        completionStart = absoluteStart;
        auto* model = static_cast<QStandardItemModel*>(completer->model());
        model->clear();
        for (const auto& note : groups->targets(noteId)) {
            auto* item = new QStandardItem(note.display);
            item->setData(note.address, Qt::UserRole);
            item->setData(note.title, Qt::UserRole + 1);
            model->appendRow(item);
        }
    }
    completer->setCompletionPrefix(query.trimmed());
    auto rect = source->cursorRect();
    rect.setWidth(350);
    completer->complete(rect);
    completer->popup()->setCurrentIndex(completer->completionModel()->index(0, 0));
}

bool MarkdownEditor::continueList()
{
    auto cursor = source->textCursor();
    if (cursor.hasSelection() || source->isReadOnly())
        return false;
    const auto line = cursor.block().text();
    const auto prefix = Markdown::listPrefix(line);
    if (prefix.marker < 0 || cursor.positionInBlock() < prefix.content)
        return false;

    cursor.beginEditBlock();
    if (line.mid(prefix.content).trimmed().isEmpty()) {
        cursor.movePosition(QTextCursor::StartOfBlock);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
    } else {
        cursor.insertBlock();
        cursor.insertText(prefix.next);
    }
    cursor.endEditBlock();
    source->setTextCursor(cursor);
    return true;
}

void MarkdownEditor::toggleTask(int blockNumber)
{
    const auto block = source->document()->findBlockByNumber(blockNumber);
    if (!block.isValid() || source->isReadOnly())
        return;
    const auto line = block.text();
    const int pos = Markdown::listPrefix(line).checkbox;
    if (pos < 0)
        return;

    QTextCursor cursor(block);
    cursor.setPosition(block.position() + pos + 1);
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    cursor.insertText(line[pos + 1] == ' ' ? "x" : " ");
    emit taskToggled();
}

bool MarkdownEditor::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == reading || watched == source) && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_K && key->modifiers() == Qt::ControlModifier) {
            editLink(linkAtCursor());
            return true;
        }
    }
    if (watched == reading) {
        if (event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->matches(QKeySequence::Undo) || key->matches(QKeySequence::Redo)) {
                if (key->matches(QKeySequence::Undo))
                    source->undo();
                else
                    source->redo();
                emit taskToggled();
                return true;
            }
        }
        return false;
    }
    if (watched == source) {
        if (event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (completer && completer->popup()->isVisible()) {
                if (key->key() == Qt::Key_Escape) {
                    completer->popup()->hide();
                    return true;
                }
                if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter || key->key() == Qt::Key_Tab) {
                    const auto index = completer->popup()->currentIndex();
                    if (index.isValid()) {
                        insertTarget(index.data(Qt::UserRole).toString(), index.data(Qt::UserRole + 1).toString());
                        return true;
                    }
                }
            }
            if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
                !(key->modifiers() & ~Qt::KeypadModifier) && continueList())
                return true;
        }
        if (event->type() == QEvent::Resize)
            reading->setGeometry(source->rect());
        if (event->type() == QEvent::FocusOut &&
            static_cast<QFocusEvent*>(event)->reason() != Qt::PopupFocusReason)
            refresh();
        if (event->type() == QEvent::FocusIn && !reading->isHidden()) {
            const int scroll = reading->verticalScrollBar()->value();
            reading->hide();
            source->verticalScrollBar()->setValue(scroll);
        }
    } else if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        auto* view = watched == reading->viewport() ? reading : source;
        const auto link = linkAt(view, help->pos());
        QToolTip::showText(help->globalPos(), LinkHandler::tooltip(link.target, groups), view);
        return true;
    } else if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseMove) {
        auto* click = static_cast<QMouseEvent*>(event);
        const bool rendered = watched == reading->viewport();
        auto* edit = rendered ? reading : source;
        const auto link = linkAt(edit, click->pos());
        const bool follow = link && (rendered || click->modifiers().testFlag(Qt::ControlModifier));
        if (click->button() == Qt::LeftButton && follow) {
            LinkHandler::open(source, link.target, groups);
            return true;
        }
        const int task = Markdown::taskAt(edit, click->pos(), rendered);
        if (event->type() == QEvent::MouseMove) {
            edit->viewport()->setCursor(task >= 0 || follow ? Qt::PointingHandCursor : Qt::IBeamCursor);
            return false;
        }
        if (click->button() == Qt::LeftButton && task >= 0) {
            toggleTask(task);
            return true;
        }
        if (rendered && click->button() == Qt::LeftButton) {
            const int pos = reading->cursorForPosition(click->pos()).position();
            auto cursor = source->textCursor();
            cursor.setPosition(offsets.value(pos, 0));
            source->setFocus(Qt::MouseFocusReason);
            source->setTextCursor(cursor);
            return true;
        }
    }
    return false;
}

void MarkdownEditor::addActions(QMenu* menu, QPoint pos)
{
    auto* format = menu->addMenu(tr("Format"));
    format->addActions(actions);
    auto* copy = menu->addAction(tr("Copy without formatting"), this, [this] {
        const auto cursor = source->textCursor();
        const auto parsed = Markdown::parse(source->toPlainText());
        // Interpret partial selections in context, including literal code spans.
        const auto begin = parsed.sourceOffsets.cbegin();
        const auto end = parsed.sourceOffsets.cend();
        const auto first = std::lower_bound(begin, end, cursor.selectionStart());
        const auto last = std::lower_bound(first, end, cursor.selectionEnd());
        QApplication::clipboard()->setText(parsed.text.mid(first - begin, last - first));
    });
    copy->setEnabled(source->textCursor().hasSelection());
    menu->addAction(tr("Paste without formatting"), this, [this] {
        source->insertPlainText(Markdown::plainText(QApplication::clipboard()->text()));
    });
    menu->addSeparator();
    linkActions(menu, pos.x() < 0 ? linkAtCursor() : linkAt(source, pos));
}

void MarkdownEditor::toggle(const QString& marker)
{
    auto cursor = source->textCursor();
    const int width = marker.size();
    if (!cursor.hasSelection()) {
        if (!width)
            return;
        cursor.insertText(marker + marker);
        cursor.setPosition(cursor.position() - width);
        source->setTextCursor(cursor);
        return;
    }

    const auto text = source->toPlainText();
    int start = cursor.selectionStart();
    int end = cursor.selectionEnd();
    const auto parsed = Markdown::parse(text);
    // Spans close from the inside out. Expand across complete wrappers so
    // bold and italic can be toggled independently even in ***text***.
    int inset = 0;
    QString replacement;
    bool removed = false;
    for (const auto& span : parsed.spans) {
        if (span.start + span.width != start || span.close != end)
            continue;
        start = span.start;
        end = span.close + span.width;
        if (width && text.mid(start, span.width) == marker) {
            replacement = text.mid(start + width, end - start - 2 * width);
            removed = true;
            break;
        }
        inset += span.width;
    }
    if (!width) {
        replacement = Markdown::plainText(text.mid(start, end - start));
        inset = 0;
    } else if (!removed) {
        QStringList lines = text.mid(start, end - start).split('\n');
        for (auto& line : lines) {
            const auto inner = line.trimmed();
            if (inner.isEmpty())
                continue;
            const int offset = line.indexOf(inner);
            const auto spans = Markdown::parse(inner).spans;
            const bool wrapped = !spans.isEmpty() && spans.last().start == 0
                && spans.last().close + width == inner.size()
                && spans.last().width == width && inner.startsWith(marker);
            if (wrapped)
                line.replace(offset, inner.size(), inner.mid(width, inner.size() - 2 * width));
            else {
                line.replace(offset, inner.size(), marker + inner + marker);
                if (lines.size() == 1 && !offset && line.size() == inner.size() + 2 * width)
                    inset += width;
            }
        }
        replacement = lines.join('\n');
    }
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.insertText(replacement);
    cursor.setPosition(start + inset);
    cursor.setPosition(start + replacement.size() - inset, QTextCursor::KeepAnchor);
    source->setTextCursor(cursor);
}

TextLink MarkdownEditor::linkAt(QTextEdit* view, QPoint pos) const
{
    if (!view->viewport()->rect().contains(pos))
        return {};
    const auto point = pos + QPoint(view->horizontalScrollBar()->value(),
                                    view->verticalScrollBar()->value());
    int index = view->document()->documentLayout()->hitTest(point, Qt::ExactHit);
    if (index < 0)
        return {};
    if (view == reading)
        index = offsets.value(index, -1);
    const auto block = source->document()->findBlock(index);
    if (!block.isValid())
        return {};
    const auto parsed = Markdown::parse(block.text());
    for (auto link : parsed.links) {
        link.start += block.position();
        link.end += block.position();
        if (index >= link.start && index < link.end)
            return link;
    }
    return {};
}

TextLink MarkdownEditor::linkAtCursor() const
{
    const auto cursor = source->textCursor();
    const auto parsed = Markdown::parse(source->toPlainText());
    for (const auto& link : parsed.links) {
        if (cursor.selectionStart() >= link.start && cursor.selectionEnd() <= link.end)
            return link;
    }
    return {};
}

void MarkdownEditor::editLink(const TextLink& link)
{
    auto cursor = source->textCursor();
    QString label = cursor.selectedText();
    QString target;
    if (link) {
        cursor.setPosition(link.start);
        cursor.setPosition(link.end, QTextCursor::KeepAnchor);
        label = link.automatic ? QString() : link.label;
        target = link.target;
    } else {
        if (label.contains(QChar::ParagraphSeparator) || label.contains(QChar::LineSeparator)) {
            QMessageBox::information(source, tr("Hyperlink"),
                                     tr("Select text on a single line to insert a link."));
            return;
        }
        if (LinkHandler::valid(label) || !LinkHandler::localPath(label).isEmpty()) {
            target = label;
            label.clear();
        } else {
            const auto clipboard = QApplication::clipboard()->text().trimmed();
            if (LinkHandler::valid(clipboard) || !LinkHandler::localPath(clipboard).isEmpty())
                target = clipboard;
        }
    }

    const auto notes = groups ? groups->targets(noteId) : QList<NoteTarget>{};
    LinkDialog dialog(source, label, target, bool(link), notes);
    if (dialog.exec() == QDialog::Accepted) {
        const auto markdown = dialog.markdown();
        if (markdown.isEmpty())
            return;
        cursor.insertText(markdown);
        source->setTextCursor(cursor);
        source->setFocus();
    }
}

void MarkdownEditor::linkActions(QMenu* menu, const TextLink& link)
{
    if (link)
        LinkHandler::addActions(menu, source, link.target, groups);
    auto* edit = menu->addAction(link ? tr("Edit link…") : tr("Insert link…"), this,
                                 [this, link] { editLink(link); });
    edit->setShortcut(QKeySequence("Ctrl+K"));
    if (link) {
        menu->addAction(tr("Remove link"), this, [this, link] {
            auto cursor = source->textCursor();
            cursor.setPosition(link.start);
            cursor.setPosition(link.end, QTextCursor::KeepAnchor);
            // Escape bare addresses so automatic recognition does not relink them.
            QString label = link.label;
            const auto links = Markdown::parse(label).links;
            for (auto it = links.crbegin(); it != links.crend(); ++it)
                label.insert(it->start, '\\');
            cursor.insertText(label);
            source->setTextCursor(cursor);
        });
    }
}
