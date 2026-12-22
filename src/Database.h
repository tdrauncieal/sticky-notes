#pragma once

#include <QString>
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

    bool matches(const QString &pattern) const
    {
        return title.contains(pattern, Qt::CaseInsensitive)
            || text.contains(pattern, Qt::CaseInsensitive);
    }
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
