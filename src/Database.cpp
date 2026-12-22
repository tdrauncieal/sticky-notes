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

bool Database::open(const QString& directory)
{
    const QString path = directory.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : directory;

    if (path.isEmpty() || !QDir().mkpath(path)) {
        qCritical() << "Cannot create database directory:" << path;
        return false;
    }

    const QString databasePath = QDir(path).absoluteFilePath("notes.db");
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(databasePath);

    if (!db.open()) {
        qCritical() << "Cannot open database at" << databasePath << db.lastError().text();
        return false;
    }

    QSqlQuery q(db);
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS notes(
            id INTEGER PRIMARY KEY,
            title TEXT,
            text TEXT,
            favorite INTEGER DEFAULT 0,
            x INTEGER,
            y INTEGER,
            w INTEGER,
            h INTEGER,
            color TEXT DEFAULT '#FFF59D'
        )
    )")) {
        qCritical() << "Cannot initialize database at" << databasePath << q.lastError().text();
        return false;
    }

    qDebug() << "Database opened at" << databasePath;
    return true;
}

bool Database::loadNotes(std::vector<NoteData>& result)
{
    std::vector<NoteData> notes;

    QSqlQuery q(db);
    if (!q.exec("SELECT id,title,text,favorite,x,y,w,h,color FROM notes")) {
        qCritical() << q.lastError();
        return false;
    }

    while(q.next())
    {
        NoteData n;

        n.id=q.value("id").toInt();
        n.title=q.value("title").toString();
        n.text=q.value("text").toString();
        n.favorite = q.value("favorite").toBool();
        n.x=q.value("x").toInt();
        n.y=q.value("y").toInt();
        n.width=q.value("w").toInt();
        n.height=q.value("h").toInt();
        n.color = q.value("color").toString();

        notes.push_back(n);
    }

    if (q.lastError().isValid()) {
        qCritical() << q.lastError();
        return false;
    }
    result = std::move(notes);
    return true;
}

static bool executeWrite(QSqlQuery& q)
{
    if (q.exec() && q.numRowsAffected() == 1)
        return true;

    qWarning() << "Expected to write one note:" << q.lastError();
    return false;
}

int Database::createNote()
{
    QSqlQuery q;

    q.prepare(
        "INSERT INTO notes(text,x,y,w,h)"
        "VALUES('',100,100,250,200)"
    );

    return executeWrite(q) ? q.lastInsertId().toInt() : 0;
}

bool Database::saveContent(const NoteData& n)
{
    QSqlQuery q;

    q.prepare(
        "UPDATE notes SET "
        "title=?,text=?,color=?,favorite=? "
        "WHERE id=?"
    );

    q.addBindValue(n.title);
    q.addBindValue(n.text);
    q.addBindValue(n.color);
    q.addBindValue(n.favorite);
    q.addBindValue(n.id);

    return executeWrite(q);
}

bool Database::saveGeometry(const NoteData& n)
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

    return executeWrite(q);
}

bool Database::deleteNote(int id)
{
    QSqlQuery q;

    q.prepare("DELETE FROM notes WHERE id=?");
    q.addBindValue(id);
    return executeWrite(q);
}
