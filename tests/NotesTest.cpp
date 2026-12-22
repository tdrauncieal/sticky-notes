#include "EmbeddedNoteWidget.h"
#include "MainWindow.h"
#include "NoteWidget.h"
#include "SearchDialog.h"

#include <QtTest>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQuery>
#include <QTextEdit>

class NotesTest : public QObject
{
    Q_OBJECT
    QTemporaryDir directory;
    Database& db = Database::instance();

private slots:
    void initTestCase()
    {
        QVERIFY(directory.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, directory.path());
        QVERIFY(db.open(directory.path()));
    }

    void cleanup()
    {
        QVERIFY(QSqlQuery().exec("DELETE FROM notes"));
    }

    void retryFailedSave()
    {
        NoteData data;
        data.id = db.createNote();
        QVERIFY(data.id);
        NoteModel model(data, this);
        QSignalSpy failures(&model, &NoteModel::saveFailed);
        QVERIFY(QSqlQuery().exec("PRAGMA query_only=ON"));
        model.edit("Test", "Pending");
        bool saved = model.save();
        QVERIFY(QSqlQuery().exec("PRAGMA query_only=OFF"));
        QVERIFY(!saved);
        QCOMPARE(failures.size(), 1);
        std::vector<NoteData> rows;
        QTRY_VERIFY_WITH_TIMEOUT(db.loadNotes(rows) && rows.size() == 1
                                 && rows.front().text == "Pending", 5000);
    }

    void favoriteOrder()
    {
        QVERIFY(db.createNote());
        QVERIFY(db.createNote());
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        const auto previews = panel.findChildren<EmbeddedNoteWidget*>();
        QCOMPARE(previews.size(), 2);
        auto* layout = previews.last()->parentWidget()->layout();
        QCOMPARE(layout->indexOf(previews.last()), 1);
        for (auto* button : previews.last()->findChildren<QPushButton*>()) {
            if (button->text() == "☆") {
                button->click();
                QCOMPARE(button->text(), QString("★"));
                QCOMPARE(layout->indexOf(previews.last()), 0);
                return;
            }
        }
        QFAIL("Favorite button missing");
    }

    void lifecycle_data()
    {
        QTest::addColumn<bool>("restored");
        QTest::addColumn<bool>("fromPanel");
        QTest::newRow("new-panel") << false << true;
        QTest::newRow("new-window") << false << false;
        QTest::newRow("restored-panel") << true << true;
        QTest::newRow("restored-window") << true << false;
    }

    void lifecycle()
    {
        QFETCH(bool, restored);
        QFETCH(bool, fromPanel);
        std::vector<NoteData> rows;
        if (restored)
            QVERIFY(db.createNote());
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        panel.show();
        if (!restored)
            QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));

        QPointer<EmbeddedNoteWidget> preview = panel.findChild<EmbeddedNoteWidget*>();
        QVERIFY(preview);
        QPointer<NoteWidget> window;
        for (auto* widget : QApplication::topLevelWidgets())
            if (auto* note = qobject_cast<NoteWidget*>(widget))
                window = note;
        QVERIFY(window);
        panel.findChild<QLineEdit*>()->setText(" FOUR ");
        QVERIFY(preview->isHidden());
        window->findChild<QTextEdit*>()->setPlainText("one\ntwo\nthree\nfour");
        QVERIFY(!preview->isHidden());
        QVERIFY(!preview->findChild<QTextEdit*>()->toPlainText().contains("four"));
        for (auto* button : preview->findChildren<QPushButton*>())
            if (button->text() == "☆")
                button->click();
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 1u);
        QVERIFY(rows.front().favorite);
        QVERIFY(rows.front().text.endsWith("four"));

        SearchDialog search;
        search.setNotes(rows);
        search.findChild<QLineEdit*>()->setText("FOUR");
        QCOMPARE(search.findChild<QListWidget*>()->count(), 1);

        QTimer::singleShot(0, [] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->button(QMessageBox::Yes)->click();
        });
        if (fromPanel)
            preview->deleteNote();
        else
            window->deleteNote();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!window);
        QVERIFY(!preview);
        QVERIFY(db.loadNotes(rows));
        QVERIFY(rows.empty());
    }
};

QTEST_MAIN(NotesTest)
#include "NotesTest.moc"
