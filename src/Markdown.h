#pragma once

#include "LinkHandler.h"
#include <QString>
#include <QTextCharFormat>
#include <QVector>

class QTextDocument;
class QTextEdit;

namespace Markdown {
enum Style : unsigned char {
    Bold = 1, Italic = 2, Underline = 4, Strike = 8,
    Highlight = 16, Code = 32, Marker = 64, ListSymbol = 128
};

// Positions use UTF-16 offsets, as do QTextCursor and QString.
struct Span {
    int start;
    int close;
    int width;
};

struct Parsed {
    QVector<TextLink> links;
    QVector<Span> spans;
    QString text;
    QVector<unsigned char> styles;
    QVector<int> sourceOffsets;
};

struct ListPrefix {
    int marker = -1;
    int content = 0;
    int checkbox = -1;
    QString next;
};

ListPrefix listPrefix(QStringView line);
int taskAt(QTextEdit* edit, QPoint point, bool rendered);
Parsed parse(const QString& source);
QString plainText(const QString& source);
QTextCharFormat format(int style);
QTextCharFormat linkFormat(const QString& address);
void render(QTextDocument* document, const Parsed& parsed, const NoteGroupManager* groups = nullptr);
}
