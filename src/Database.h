#pragma once

#include <QString>
#include <QSqlDatabase>
#include <vector>

struct NoteData
{
    int id;
    QString title;
    QString text;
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

    bool open();

    std::vector<NoteData> loadNotes();

    int createNote();

    void saveNote(const NoteData& note);
    void saveContent(const NoteData& n);
    void saveGeometry(const NoteData& n);

    void deleteNote(int id);

private:
    Database();

    QSqlDatabase db;
};
