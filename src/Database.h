#pragma once

#include <QString>
#include <QSqlDatabase>
#include <vector>

struct NoteData
{
    int id;
    QString title;
    QString text;
    bool favorite = false;
    int x;
    int y;
    int width;
    int height;
    QString color;
};

class Database
{
public:
    static Database& instance();

    bool open(const QString& directory = {});

    std::vector<NoteData> loadNotes();

    int createNote();

    void saveContent(const NoteData& n);
    void saveGeometry(const NoteData& n);

    void deleteNote(int id);

private:
    Database();

    QSqlDatabase db;
};
