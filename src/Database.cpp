#include "Database.h"
#include "Markdown.h"

#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>
#include <QDir>
#include <QStandardPaths>

bool NoteData::matches(const QString& pattern) const
{
    return title.contains(pattern, Qt::CaseInsensitive)
        || text.contains(pattern, Qt::CaseInsensitive)
        || Markdown::plainText(text).contains(pattern, Qt::CaseInsensitive);
}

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
            rolled_up INTEGER NOT NULL DEFAULT 0,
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

    if (!db.record("notes").contains("rolled_up") &&
        !q.exec("ALTER TABLE notes ADD COLUMN rolled_up INTEGER NOT NULL DEFAULT 0")) {
        qCritical() << "Cannot add note roll-up state:" << q.lastError();
        return false;
    }

    if (!q.exec("PRAGMA foreign_keys = ON") || !db.transaction()) {
        qCritical() << "Cannot initialize note groups" << q.lastError() << db.lastError();
        return false;
    }
    const auto columns = db.record("notes");
    const auto addColumn = [&](const QString& name, const QString& definition) {
        return columns.contains(name) ||
            q.exec("ALTER TABLE notes ADD COLUMN " + name + " " + definition);
    };
    const auto migrateIds = [&] {
        QSqlQuery rows(db);
        if (!rows.exec("SELECT id FROM notes WHERE uuid IS NULL OR uuid=''"))
            return false;
        QList<int> ids;
        while (rows.next())
            ids.append(rows.value(0).toInt());
        if (rows.lastError().isValid())
            return false;
        rows.finish();
        if (!q.prepare("UPDATE notes SET uuid=? WHERE id=?"))
            return false;
        for (int id : ids) {
            q.bindValue(0, QUuid::createUuid().toString(QUuid::WithoutBraces));
            q.bindValue(1, id);
            if (!q.exec())
                return false;
        }
        return true;
    };
    if (!addColumn("uuid", "TEXT") || !migrateIds() ||
        !q.exec("CREATE UNIQUE INDEX IF NOT EXISTS notes_uuid ON notes(uuid)") ||
        !addColumn("parent_id", "INTEGER REFERENCES notes(id) ON DELETE SET NULL") ||
        !addColumn("visible", "INTEGER NOT NULL DEFAULT 1") ||
        !addColumn("children_visible", "INTEGER NOT NULL DEFAULT 1") ||
        !q.exec("CREATE INDEX IF NOT EXISTS notes_parent ON notes(parent_id)") ||
        !db.commit()) {
        qCritical() << "Cannot migrate note groups" << q.lastError() << db.lastError();
        db.rollback();
        return false;
    }

    qDebug() << "Database opened at" << databasePath;
    return true;
}

bool Database::loadNotes(std::vector<NoteData>& result)
{
    std::vector<NoteData> notes;

    QSqlQuery q(db);
    if (!q.exec("SELECT id,title,text,favorite,rolled_up,x,y,w,h,color,parent_id,visible,children_visible,uuid FROM notes ORDER BY id")) {
        qCritical() << q.lastError();
        return false;
    }

    while(q.next())
    {
        NoteData n;

        n.uuid = q.value("uuid").toString();
        n.id=q.value("id").toInt();
        n.title=q.value("title").toString();
        n.text=q.value("text").toString();
        n.favorite = q.value("favorite").toBool();
        n.rolledUp = q.value("rolled_up").toBool();
        n.x=q.value("x").toInt();
        n.y=q.value("y").toInt();
        n.width=q.value("w").toInt();
        n.height=q.value("h").toInt();
        n.color = q.value("color").toString();

        n.parentId = q.value("parent_id").toInt();
        n.visible = q.value("visible").toBool();
        n.childrenVisible = q.value("children_visible").toBool();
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

int Database::createNote(const NoteData& data)
{
    QSqlQuery q;

    q.prepare(
        "INSERT INTO notes(text,x,y,w,h,color,uuid,parent_id) "
        "SELECT '',?,?,?,?,?,?,NULLIF(?,0) WHERE ?=0 OR EXISTS "
        "(SELECT 1 FROM notes WHERE id=? AND parent_id IS NULL)"
    );

    q.addBindValue(data.x);
    q.addBindValue(data.y);
    q.addBindValue(data.width);
    q.addBindValue(data.height);
    q.addBindValue(data.color);
    q.addBindValue(data.uuid);
    q.addBindValue(data.parentId);
    q.addBindValue(data.parentId);
    q.addBindValue(data.parentId);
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
        "x=?,y=?,w=?,h=?,rolled_up=?,visible=?,children_visible=? "
        "WHERE id=?"
    );

    q.addBindValue(n.x);
    q.addBindValue(n.y);
    q.addBindValue(n.width);
    q.addBindValue(n.height);
    q.addBindValue(n.rolledUp);
    q.addBindValue(n.visible);
    q.addBindValue(n.childrenVisible);
    q.addBindValue(n.id);

    return executeWrite(q);
}

bool Database::setParent(int childId, int parentId)
{
    // Check both ends in the write itself, including changes made since the menu opened.
    QSqlQuery q(db);
    q.prepare(R"(
        UPDATE notes SET parent_id=NULLIF(:parent,0)
        WHERE id=:child AND (:parent=0 OR (
            :parent<>:child AND parent_id IS NULL
            AND EXISTS (SELECT 1 FROM notes WHERE id=:parent AND parent_id IS NULL)
            AND NOT EXISTS (SELECT 1 FROM notes WHERE parent_id=:child)
        ))
    )");
    q.bindValue(":parent", parentId);
    q.bindValue(":child", childId);
    return executeWrite(q);
}

bool Database::deleteNote(int id)
{
    QSqlQuery q;

    q.prepare("DELETE FROM notes WHERE id=?");
    q.addBindValue(id);
    return executeWrite(q);
}
