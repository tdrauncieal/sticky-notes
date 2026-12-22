#pragma once

#include <QString>
#include <QTextCharFormat>
#include <QVector>

class QTextDocument;

namespace Markdown {
enum Style : unsigned char {
    Bold = 1, Italic = 2, Underline = 4, Strike = 8,
    Highlight = 16, Code = 32, Marker = 64
};

// Positions use UTF-16 offsets, as do QTextCursor and QString.
struct Span {
    int start;
    int close;
    int width;
};

struct Parsed {
    QVector<Span> spans;
    QString text;
    QVector<unsigned char> styles;
    QVector<int> sourceOffsets;
};

Parsed parse(const QString& source);
QString plainText(const QString& source);
QTextCharFormat format(int style);
void render(QTextDocument* document, const Parsed& parsed);
}
