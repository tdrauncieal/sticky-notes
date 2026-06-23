#include "Database.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDir>
#include <QStandardPaths>

Database::Database()
{
}

Database& Database::instance()
{
    static Database d;
    return d;
}

bool Database::open()
{
    auto path =
        QStandardPaths::writableLocation(
            QStandardPaths::AppDataLocation);

    QDir().mkpath(path);

    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(path + "/notes.db");

    if (!db.open())
        return false;

    QSqlQuery q;

    qDebug() << "Database opened at" << path;
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS notes(
            id INTEGER PRIMARY KEY,
            title TEXT,
            text TEXT,
            x INTEGER,
            y INTEGER,
            w INTEGER,
            h INTEGER,
            color TEXT DEFAULT '#FFF59D'
        )
    )"))
        qDebug() << q.lastError().text();

    return true;
}

std::vector<NoteData> Database::loadNotes()
{
    std::vector<NoteData> notes;

    QSqlQuery q("SELECT * FROM notes");

    while(q.next())
    {
        NoteData n;

        n.id=q.value("id").toInt();
        n.title=q.value("title").toString();
        n.text=q.value("text").toString();
        n.x=q.value("x").toInt();
        n.y=q.value("y").toInt();
        n.width=q.value("w").toInt();
        n.height=q.value("h").toInt();
        n.color = q.value("color").toString();

        notes.push_back(n);
    }

    return notes;
}

int Database::createNote()
{
    QSqlQuery q;

    q.prepare(
        "INSERT INTO notes(text,x,y,w,h)"
        "VALUES('',100,100,250,200)"
    );

    q.exec();

    return q.lastInsertId().toInt();
}

void Database::saveNote(const NoteData& n)
{
    QSqlQuery q;

    q.prepare(
        "UPDATE notes SET "
        "title=?,text=?,x=?,y=?,w=?,h=?,color=? "
        "WHERE id=?"
    );

    q.addBindValue(n.title);
    q.addBindValue(n.text);
    q.addBindValue(n.x);
    q.addBindValue(n.y);
    q.addBindValue(n.width);
    q.addBindValue(n.height);
    q.addBindValue(n.color);
    q.addBindValue(n.id);

    q.exec();
}

void Database::saveContent(const NoteData& n)
{
    QSqlQuery q;

    q.prepare(
        "UPDATE notes SET "
        "title=?,text=?,color=? "
        "WHERE id=?"
    );

    q.addBindValue(n.title);
    q.addBindValue(n.text);
    q.addBindValue(n.color);
    q.addBindValue(n.id);

    q.exec();
}

void Database::saveGeometry(const NoteData& n)
{
    QSqlQuery q;

    q.prepare(
        "UPDATE notes SET "
        "x=?,y=?,w=?,h=? "
        "WHERE id=?"
    );

    q.addBindValue(n.x);
    q.addBindValue(n.y);
    q.addBindValue(n.width);
    q.addBindValue(n.height);
    q.addBindValue(n.id);

    q.exec();
}

void Database::deleteNote(int id)
{
    QSqlQuery q;

    q.prepare("DELETE FROM notes WHERE id=?");
    q.addBindValue(id);
    q.exec();
}
