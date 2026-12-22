#include "Markdown.h"

#include <algorithm>
#include <QFontDatabase>
#include <QTextCursor>
#include <QTextDocument>

namespace Markdown {
namespace {
struct Opening {
    int start;
    int length;
    int style;
};

void parseLine(const QString& text, int start, int end, Parsed& result)
{
    auto& styles = result.styles;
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
                std::fill(styles.begin() + i + 1, styles.begin() + close, Code);
                i = close + 1;
            } else {
                ++i;
            }
            continue;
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
            result.text += source[i];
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

void render(QTextDocument* document, const Parsed& parsed)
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
            cursor.setCharFormat(format(style));
        }
        i = end;
    }
    cursor.endEditBlock();
}
}
