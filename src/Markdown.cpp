#include "Markdown.h"
#include "NoteGroupManager.h"

#include <algorithm>
#include <QFontDatabase>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextCursor>
#include <QTextDocument>

namespace Markdown {
ListPrefix listPrefix(QStringView line)
{
    static const QRegularExpression pattern(
        R"(^([ \t]*)([-+*]|([0-9]{1,9})[.)])([ \t]+)(?:\[([ xX])\](?:[ \t]+|$))?)");
    const auto match = pattern.matchView(line);
    if (!match.hasMatch())
        return {};

    ListPrefix prefix;
    prefix.marker = match.capturedStart(2);
    prefix.content = match.capturedEnd();
    QString marker = match.captured(2);
    if (match.hasCaptured(3)) {
        const QString digits = match.captured(3);
        marker = QString::number(digits.toInt() + 1).rightJustified(digits.size(), '0') + marker.back();
    }
    prefix.next = match.captured(1) + marker + match.captured(4);
    if (match.hasCaptured(5)) {
        prefix.checkbox = match.capturedStart(5) - 1;
        prefix.next += "[ ] ";
    }
    return prefix;
}

// Return the logical line, even when a long task wraps onto several rows.
int taskAt(QTextEdit* edit, QPoint point, bool rendered)
{
    auto cursor = edit->cursorForPosition(point);
    const auto block = cursor.block();
    const auto line = block.text();
    int start = -1;
    if (rendered) {
        const auto prefix = listPrefix(line);
        start = prefix.content;
        while (start < line.size() && line[start].isSpace())
            ++start;
        if (start >= line.size() || (line[start] != u'☐' && line[start] != u'☑'))
            return -1;
        cursor.setPosition(block.position() + start);
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        if (!cursor.charFormat().property(QTextFormat::UserProperty).toBool())
            return -1;
    } else {
        start = listPrefix(line).checkbox;
    }
    if (start < 0)
        return -1;

    cursor.setPosition(block.position() + start);
    QRect box = edit->cursorRect(cursor);
    cursor.setPosition(cursor.position() + (rendered ? 1 : 3));
    box = box.united(edit->cursorRect(cursor));
    return box.contains(point) ? block.blockNumber() : -1;
}

namespace {
struct Opening {
    int start;
    int length;
    int style;
};

void parseLine(const QString& text, int start, int end, Parsed& result)
{
    auto& styles = result.styles;
    const auto prefix = listPrefix(QStringView(text).mid(start, end - start));
    if (prefix.marker >= 0) {
        const int marker = start + prefix.marker;
        if (prefix.checkbox >= 0) {
            const int box = start + prefix.checkbox;
            if (!text[marker].isDigit())
                std::fill(styles.begin() + marker, styles.begin() + box, Marker);
            styles[box] = ListSymbol;
            styles[box + 1] = styles[box + 2] = Marker;
            if (text[box + 1] != ' ')
                std::fill(styles.begin() + start + prefix.content, styles.begin() + end, Strike);
        } else if (!text[marker].isDigit()) {
            styles[marker] = ListSymbol;
        }
        start += prefix.content;
    }
    QVector<Opening> stack;
    for (int i = start; i < end;) {
        const QChar ch = text[i];
        if (ch == '\\' && i + 1 < end && QStringLiteral("\\*~_=`").contains(text[i + 1])) {
            styles[i] = Marker;
            i += 2;
            continue;
        }
        if (ch == '`') {
            const int close = text.indexOf('`', i + 1);
            if (close > i + 1 && close < end) {
                result.spans.append({i, close, 1});
                styles[i] = styles[close] = Marker;
                for (int k = i + 1; k < close; ++k)
                    styles[k] |= Code;
                i = close + 1;
            } else {
                ++i;
            }
            continue;
        }

        if (ch == '[' || ch == 'h' || ch == 'H') {
            auto link = LinkHandler::parseAt(QStringView(text).left(end), i);
            if (link) {
                if (link.shorthand) {
                    styles[i] = styles[i + 1] = Marker;
                    styles[link.end - 1] = styles[link.end - 2] = Marker;
                } else if (!link.automatic) {
                    styles[i] |= Marker;
                    const int close = link.end - link.target.size() - 3;
                    for (int k = i + 1; k < close; ++k) {
                        if (text[k] == '\\' && k + 1 < close && QStringLiteral("[]\\").contains(text[k + 1]))
                            styles[k++] |= Marker;
                    }
                    std::fill(styles.begin() + close, styles.begin() + link.end, Marker);
                }
                i = link.end;
                result.links.append(link);
                continue;
            }
        }
        if (ch == '\\' && i + 1 < end) {
            if (auto literal = LinkHandler::parseAt(QStringView(text).mid(i + 1, end - i - 1), 0)) {
                styles[i] |= Marker;
                i += 1 + literal.end;
                continue;
            }
        }

        int style = 0;
        int length = 2;
        const bool pair = i + 1 < end && text[i + 1] == ch;
        if (ch == '*') {
            // Consume closing stars inside out, e.g. ***bold italic***.
            const bool closeItalic = !stack.isEmpty() && stack.last().style == Italic
                && i > start && !text[i - 1].isSpace();
            length = pair && !closeItalic ? 2 : 1;
            style = length == 2 ? Bold : Italic;
        } else if (pair && ch == '_') {
            style = Underline;
        } else if (pair && ch == '~') {
            style = Strike;
        } else if (pair && ch == '=') {
            style = Highlight;
        } else {
            ++i;
            continue;
        }

        if (!stack.isEmpty() && stack.last().style == style &&
            i > stack.last().start + length && !text[i - 1].isSpace()) {
            const auto open = stack.takeLast();
            result.spans.append({open.start, i, open.length});
            for (int k = 0; k < length; ++k)
                styles[open.start + k] = styles[i + k] = Marker;
            for (int k = open.start + length; k < i; ++k)
                styles[k] |= style;
        } else if (i + length < end && !text[i + length].isSpace()) {
            stack.append({i, length, style});
        }
        i += length;
    }
}
}

Parsed parse(const QString& source)
{
    Parsed result;
    result.styles.fill(0, source.size());
    int start = 0;
    for (int i = 0; i <= source.size(); ++i) {
        if (i == source.size() || source[i] == '\n') {
            parseLine(source, start, i, result);
            start = i + 1;
        }
    }
    result.text.reserve(source.size());
    result.sourceOffsets.reserve(source.size() + 1);
    for (int i = 0; i < source.size(); ++i) {
        if (!(result.styles[i] & Marker)) {
            if (result.styles[i] & ListSymbol) {
                if (source[i] == '[')
                    result.text += source[i + 1] == ' ' ? u'☐' : u'☑';
                else
                    result.text += u'•';
            } else {
                result.text += source[i];
            }
            result.sourceOffsets.append(i);
        }
    }
    result.sourceOffsets.append(source.size());
    return result;
}

QString plainText(const QString& source)
{
    return parse(source).text;
}

QTextCharFormat format(int style)
{
    QTextCharFormat f;
    if (style & Marker) {
        f.setForeground(QColor("#655D54"));
        return f;
    }
    if (style & ListSymbol) {
        f.setProperty(QTextFormat::UserProperty, true);
        f.setFontWeight(QFont::Bold);
    }
    if (style & Bold)
        f.setFontWeight(QFont::Bold);
    if (style & Italic)
        f.setFontItalic(true);
    if (style & Underline)
        f.setFontUnderline(true);
    if (style & Strike)
        f.setFontStrikeOut(true);
    if (style & Code) {
        f.setFontFamilies({QFontDatabase::systemFont(QFontDatabase::FixedFont).family()});
        f.setFontFixedPitch(true);
        f.setBackground(QColor(0, 0, 0, 26));
    }
    if (style & Highlight) {
        f.setForeground(QColor("#261D00"));
        f.setBackground(QColor("#FFCA28"));
    }
    return f;
}

QTextCharFormat linkFormat(const QString& address)
{
    QTextCharFormat format;
    format.setAnchor(true);
    format.setAnchorHref(address);
    format.setFontUnderline(true);
    format.setForeground(QColor(LinkHandler::internal(address) ? "#552485" : "#003F82"));
    return format;
}

void render(QTextDocument* document, const Parsed& parsed, const NoteGroupManager* groups)
{
    document->setPlainText(parsed.text);
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    for (int i = 0; i < parsed.text.size();) {
        const int style = parsed.styles[parsed.sourceOffsets[i]];
        int end = i + 1;
        while (end < parsed.text.size() && parsed.styles[parsed.sourceOffsets[end]] == style)
            ++end;
        if (style) {
            cursor.setPosition(i);
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            auto visual = format(style);
            if ((style & ListSymbol) && parsed.text[i] != u'•')
                visual.setProperty(QTextFormat::FontSizeAdjustment, 1);
            cursor.setCharFormat(visual);
        }
        i = end;
    }
    const auto begin = parsed.sourceOffsets.cbegin();
    const auto end = parsed.sourceOffsets.cend();
    for (const auto& link : parsed.links) {
        const auto first = std::lower_bound(begin, end, link.start);
        const auto last = std::lower_bound(first, end, link.end);
        cursor.setPosition(first - begin);
        cursor.setPosition(last - begin, QTextCursor::KeepAnchor);
        auto visual = linkFormat(link.target);
        if (groups && LinkHandler::internal(link.target) && !groups->resolve(link.target)) {
            visual.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            visual.setForeground(QColor("#942321"));
        }
        cursor.mergeCharFormat(visual);
    }
    cursor.endEditBlock();
}
}
