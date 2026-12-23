#pragma once

#include <QString>
#include <QUuid>
#include <QSqlDatabase>
#include <vector>

struct NoteData
{
    int id = 0;
    QString title;
    QString text;
    bool favorite = false;
    bool rolledUp = false;
    int x = 100;
    int y = 100;
    int width = 250;
    int height = 200;
    QString color = "#FFF59D";

    int parentId = 0;
    bool visible = true;
    bool childrenVisible = true;

    QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);

    bool matches(const QString &pattern) const;
};

class Database
{
public:
    static Database& instance();

    bool open(const QString& directory = {});

    bool loadNotes(std::vector<NoteData>& notes);

    int createNote(const NoteData& data = {});

    bool saveContent(const NoteData& n);
    bool saveGeometry(const NoteData& n);

    bool setParent(int childId, int parentId);
    bool deleteNote(int id);

private:
    Database();

    QSqlDatabase db;
};
