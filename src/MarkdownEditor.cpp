#include "MarkdownEditor.h"
#include "Markdown.h"

#include <algorithm>
#include <QApplication>
#include <QClipboard>
#include <QFocusEvent>
#include <QMenu>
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
        const auto styles = Markdown::parse(text).styles;
        for (int i = 0; i < styles.size();) {
            int end = i + 1;
            while (end < styles.size() && styles[end] == styles[i])
                ++end;
            if (styles[i])
                setFormat(i, end - i, Markdown::format(styles[i]));
            i = end;
        }
    }
};

struct Command {
    const char* name;
    const char* marker;
    const char* shortcut;
};
constexpr Command commands[] = {
    {"Bold", "**", "Ctrl+B"}, {"Italic", "*", "Ctrl+I"},
    {"Underline", "__", "Ctrl+U"}, {"Strikethrough", "~~", "Ctrl+Shift+S"},
    {"Highlight", "==", "Ctrl+Shift+H"}, {"Code", "`", "Ctrl+E"},
    {"Clear formatting", "", "Ctrl+\\"}
};

}

MarkdownEditor::MarkdownEditor(QTextEdit* editor)
    : QObject(editor), source(editor), reading(new QTextEdit(editor))
{
    source->setAcceptRichText(false);
    new Highlighter(source->document());
    reading->setObjectName("markdownReading");
    reading->setReadOnly(true);
    reading->setUndoRedoEnabled(false);
    reading->setFocusPolicy(Qt::NoFocus);
    reading->setContextMenuPolicy(Qt::CustomContextMenu);
    reading->setGeometry(source->rect());
    reading->viewport()->installEventFilter(this);
    source->installEventFilter(this);
    connect(reading, &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
        source->setFocus();
        emit source->customContextMenuRequested(pos);
    });
    connect(source, &QTextEdit::textChanged, this, [this] {
        dirty = true;
        if (!source->hasFocus())
            refresh();
    });

    for (auto command : commands) {
        auto* action = new QAction(QString::fromUtf8(command.name), source);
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
    if (dirty) {
        auto parsed = Markdown::parse(source->toPlainText());
        Markdown::render(reading->document(), parsed);
        offsets = std::move(parsed.sourceOffsets);
        dirty = false;
    }
    reading->verticalScrollBar()->setValue(source->verticalScrollBar()->value());
    reading->show();
    reading->raise();
}

bool MarkdownEditor::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == source) {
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
    } else if (event->type() == QEvent::MouseButtonPress) {
        auto* click = static_cast<QMouseEvent*>(event);
        if (click->button() == Qt::LeftButton) {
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

void MarkdownEditor::addActions(QMenu* menu)
{
    auto* format = menu->addMenu("Format");
    format->addActions(actions);
    auto* copy = menu->addAction("Copy without formatting", this, [this] {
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
    menu->addAction("Paste without formatting", this, [this] {
        source->insertPlainText(Markdown::plainText(QApplication::clipboard()->text()));
    });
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
