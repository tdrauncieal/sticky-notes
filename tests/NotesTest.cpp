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
#include <QMenu>
#include <QScreen>
#include <QSystemTrayIcon>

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

    void sessionColorAndWindowTypes()
    {
        const QString green = "#A5D6A7";
        const QString blue = "#90CAF9";
        QVERIFY(db.createNote(NoteData{.color = green}));
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        {
            MainWindow panel(rows);
            QVERIFY(panel.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
            QCOMPARE(panel.windowType(), Qt::Window);
            auto* original = panel.findChild<NoteModel*>();
            QVERIFY(original);
            QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
            auto* second = panel.findChildren<NoteModel*>().last();
            QCOMPARE(second->data().color, NoteData{}.color);
            second->setColor(blue);
            QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
            QCOMPARE(panel.findChildren<NoteModel*>().last()->data().color, blue);
            original->setColor(green);
            QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
            QVERIFY(db.loadNotes(rows));
            QCOMPARE(rows.size(), 4u);
            QCOMPARE(rows[2].color, blue);
            QCOMPARE(rows[3].color, green);
            int count = 0;
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (auto* note = qobject_cast<NoteWidget*>(widget)) {
                    QCOMPARE(note->windowType(), Qt::Tool);
                    QVERIFY(note->isVisible());
                    ++count;
                }
            }
            QCOMPARE(count, 4);
        }
        MainWindow restarted(rows);
        QVERIFY(QMetaObject::invokeMethod(&restarted, "createNote"));
        QCOMPARE(restarted.findChildren<NoteModel*>().last()->data().color, NoteData{}.color);
    }

    void cascadeAndExpandedSize()
    {
        MainWindow panel({});
        QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
        NoteWidget* first = nullptr;
        for (auto* widget : QApplication::topLevelWidgets())
            if (auto* note = qobject_cast<NoteWidget*>(widget))
                first = note;
        QVERIFY(first);
        const QRect area = first->screen()->availableGeometry();
        first->resize(310, 211);
        first->move(area.bottomRight() - QPoint(309, 210));
        const QPoint anchor = first->pos();
        first->setRolledUp(true);
        QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 2u);
        const auto& next = rows.back();
        QVERIFY(!next.rolledUp);
        QCOMPARE(QSize(next.width, next.height), QSize(310, 211));
        QCOMPARE(QPoint(next.x, next.y), anchor - QPoint(28, 28));
        QVERIFY(area.contains(QRect(next.x, next.y, next.width, next.height)));
    }

    void cascadeAfterDeletion()
    {
        QVERIFY(db.createNote(NoteData{.x = 75, .y = 80}));
        QVERIFY(db.createNote(NoteData{.x = 175, .y = 180}));
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        auto models = panel.findChildren<NoteModel*>();
        QCOMPARE(models.size(), 2);
        models.last()->setFavorite(true);
        QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(QPoint(rows.back().x, rows.back().y), QPoint(203, 208));
        const int id = rows.back().id;
        QVERIFY(db.deleteNote(id));
        QVERIFY(QMetaObject::invokeMethod(&panel, "onNoteDeleted", Q_ARG(int, id)));
        QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(QPoint(rows.back().x, rows.back().y), QPoint(203, 208));
    }

    void newNoteTakesFocus()
    {
        MainWindow panel({});
        panel.show();
        for (int i = 0; i < 2; ++i) {
            QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
            std::vector<NoteData> rows;
            QVERIFY(db.loadNotes(rows));
            QCOMPARE(rows.size(), size_t(i + 1));
            QCoreApplication::processEvents();
            auto* active = qobject_cast<NoteWidget*>(QApplication::activeWindow());
            QVERIFY(active);
            QCOMPARE(active->id(), rows.back().id);
            QVERIFY(active->isVisible());
        }
    }

    void avoidPanel()
    {
        MainWindow panel({});
        panel.setGeometry(50, 50, 250, 250);
        panel.show();
        QVERIFY(QMetaObject::invokeMethod(&panel, "createNote"));
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 1u);
        const auto& n = rows.front();
        const QRect rect(n.x, n.y, n.width, n.height);
        QVERIFY(!panel.frameGeometry().intersects(rect));
        QVERIFY(panel.screen()->availableGeometry().contains(rect));
    }

    void rollUp()
    {
        NoteData data;
        data.id = db.createNote();
        QVERIFY(data.id);
        data.text = "Content";
        NoteModel model(data, this);
        NoteWidget window(model);
        window.resize(320, 270);
        window.show();
        auto* button = window.findChild<QPushButton*>("rollButton");
        auto* title = window.findChild<QLineEdit*>();
        auto* editor = window.findChild<QTextEdit*>();
        QVERIFY(button && title && editor);
        const auto original = window.size();
        button->click();
        QVERIFY(title->isVisible());
        QVERIFY(!editor->isVisible());
        QCOMPARE(window.height(), title->parentWidget()->height());
        QCOMPARE(window.width(), original.width());
        window.move(180, 140);
        window.close();
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 1u);
        QCOMPARE(rows.front().height, original.height());
        QCOMPARE(rows.front().x, window.x());
        QVERIFY(rows.front().rolledUp);
        NoteModel restored(rows.front(), this);
        NoteWidget reopened(restored);
        reopened.show();
        QCOMPARE(reopened.height(), window.height());
        QVERIFY(reopened.findChild<QTextEdit*>()->isHidden());
        reopened.setRolledUp(false);
        QCOMPARE(reopened.size(), original);
        QVERIFY(db.loadNotes(rows));
        QVERIFY(!rows.front().rolledUp);
        window.show();

        auto scroll = [title](int delta) {
            QWheelEvent event(QPointF(), title->mapToGlobal(QPoint()), {}, QPoint(0, delta),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(title, &event);
        };
        scroll(120);
        scroll(-120);
        QCOMPARE(window.size(), original);
        QVERIFY(editor->isVisible());
        QCOMPARE(editor->toPlainText(), data.text);
        scroll(120);
        QVERIFY(!editor->isVisible());
        button->click();
        QCOMPARE(window.size(), original);
        QTest::mouseDClick(title, Qt::LeftButton);
        QVERIFY(!title->isReadOnly());
    }

    void rollAll()
    {
        QVERIFY(db.createNote());
        QVERIFY(db.createNote());
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        auto* tray = panel.findChild<QSystemTrayIcon*>();
        QVERIFY(tray && tray->contextMenu());
        auto trigger = [tray](const QString& label) {
            for (auto* action : tray->contextMenu()->actions()) {
                if (action->text() == label) {
                    action->trigger();
                    return true;
                }
            }
            return false;
        };
        QVERIFY(trigger("Hide all"));
        QVERIFY(trigger("Roll up all"));
        QVERIFY(trigger("Roll up all"));
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 2u);
        for (const auto& row : rows) {
            QVERIFY(row.rolledUp);
            QCOMPARE(row.height, 200);
        }
        QVERIFY(trigger("Expand all"));
        QVERIFY(db.loadNotes(rows));
        for (const auto& row : rows)
            QVERIFY(!row.rolledUp);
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
