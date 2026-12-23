#pragma once

#include <QList>
#include <QString>
#include <QStringView>

class QMenu;
class QWidget;

class NoteGroupManager;

struct NoteTarget {
    QString address;
    QString title;
    QString display;
    QString search;
};

struct TextLink {
    int start = -1;
    int end = -1; // exclusive source offset
    QString label;
    QString target;
    bool automatic = false;
    bool shorthand = false;

    explicit operator bool() const { return start >= 0; }
};

namespace LinkHandler {
bool valid(QStringView address);
QString localPath(QStringView address);
QString localError(const QString& path);
bool internal(QStringView address);
QString markdown(QString label, const QString& address);
TextLink parseAt(QStringView line, int pos);
void open(QWidget* parent, const QString& address, NoteGroupManager* groups);
void addActions(QMenu* menu, QWidget* parent, const QString& address, NoteGroupManager* groups);
QString tooltip(const QString& address, const NoteGroupManager* groups);
}
