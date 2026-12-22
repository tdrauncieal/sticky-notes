#include "EmbeddedNoteWidget.h"
#include "MainWindow.h"
#include "Markdown.h"
#include "MarkdownEditor.h"
#include <QClipboard>
#include <QScrollBar>
#include "NoteGroupManager.h"
#include "NoteWidget.h"
#include "SearchDialog.h"

#include <QtTest>
#include <QLabel>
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

    void continueLists_data()
    {
        QTest::addColumn<QString>("initial");
        QTest::addColumn<QString>("prefix");
        QTest::newRow("bullet") << "- Buy bread" << "- ";
        QTest::newRow("indented") << "  * Milk" << "  * ";
        QTest::newRow("plus") << "+ Buy" << "+ ";
        QTest::newRow("number") << "9. Review" << "10. ";
        QTest::newRow("number with indent") << "  01) One" << "  02) ";
        QTest::newRow("task") << "- [ ] Buy" << "- [ ] ";
        QTest::newRow("completed") << "  - [x] **Bread**" << "  - [ ] ";
        QTest::newRow("numbered task") << "1. [X] End" << "2. [ ] ";
    }

    void continueLists()
    {
        QFETCH(QString, initial);
        QFETCH(QString, prefix);
        QTextEdit edit;
        MarkdownEditor editor(&edit);
        edit.setPlainText(initial);
        edit.moveCursor(QTextCursor::End);
        QTest::keyClick(&edit, Qt::Key_Return);
        QCOMPARE(edit.toPlainText(), initial + "\n" + prefix);
        QTest::keyClick(&edit, Qt::Key_Enter, Qt::KeypadModifier);
        QCOMPARE(edit.toPlainText(), initial + "\n");
        edit.undo();
        QCOMPARE(edit.toPlainText(), initial + "\n" + prefix);
        edit.undo();
        QCOMPARE(edit.toPlainText(), initial);
    }

    void splitListAndKeepOrdinaryText()
    {
        QTextEdit edit;
        MarkdownEditor editor(&edit);
        edit.setPlainText("1. onetwo");
        auto cursor = edit.textCursor();
        cursor.setPosition(6);
        edit.setTextCursor(cursor);
        QTest::keyClick(&edit, Qt::Key_Return);
        QCOMPARE(edit.toPlainText(), "1. one\n2. two");
        edit.setPlainText("Price - 2.50");
        edit.moveCursor(QTextCursor::End);
        QTest::keyClick(&edit, Qt::Key_Return);
        QCOMPARE(edit.toPlainText(), "Price - 2.50\n");
        QCOMPARE(Markdown::plainText("* **Bread**\n- Milk\n1. Total"), "• Bread\n• Milk\n1. Total");
    }

    void interactiveTasks()
    {
        const int id = db.createNote();
        QVERIFY(id);
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        const QString initial = "- [x] **Bread**\n- [ ] Milk\n3. [X] Tea";
        rows.front().text = initial;
        MainWindow panel(rows);
        panel.show();
        auto* note = panel.findChild<NoteGroupManager*>()->window(id);
        auto* source = note->findChild<QTextEdit*>();
        auto* reading = source->findChild<QTextEdit*>("markdownReading");
        auto* preview = panel.findChild<EmbeddedNoteWidget*>();
        auto* panelText = preview->findChild<QTextEdit*>();
        QCoreApplication::processEvents();
        QCOMPARE(panelText->toPlainText(), "☑ Bread\n☐ Milk\n3. ☑ Tea");
        QVERIFY(panelText->document()->find("Bread").charFormat().fontStrikeOut());
        QCOMPARE(panelText->document()->find("Bread").charFormat().fontWeight(), int(QFont::Bold));
        QVERIFY(!panelText->document()->find("Milk").charFormat().fontStrikeOut());

        auto center = [](QTextEdit* edit, const QString& token) {
            auto cursor = edit->document()->find(token, 0, QTextDocument::FindCaseSensitively);
            const auto right = edit->cursorRect(cursor);
            cursor.setPosition(cursor.selectionStart());
            return right.united(edit->cursorRect(cursor)).center();
        };
        const auto point = panelText->viewport()->mapTo(preview, center(panelText, "☐"));
        QTest::mouseClick(preview, Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.front().text, "- [x] **Bread**\n- [x] Milk\n3. [X] Tea");
        QVERIFY(panelText->document()->find("Milk").charFormat().fontStrikeOut());
        source->undo();
        QCOMPARE(source->toPlainText(), initial);
        note->activateWindow();
        source->setFocus();
        QTRY_VERIFY(source->hasFocus());
        QTest::mouseClick(source->viewport(), Qt::LeftButton, Qt::NoModifier, center(source, "[X]"));
        QCOMPARE(source->toPlainText(), "- [x] **Bread**\n- [ ] Milk\n3. [ ] Tea");
        note->findChild<QLineEdit*>()->setFocus();
        QTRY_VERIFY(reading->isVisible());
        QTest::mouseClick(reading->viewport(), Qt::LeftButton, Qt::NoModifier, center(reading, "☑"));
        QCOMPARE(source->toPlainText(), "- [ ] **Bread**\n- [ ] Milk\n3. [ ] Tea");
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.front().text, source->toPlainText());
        QVERIFY(reading->isVisible());
        QCOMPARE(reading->toPlainText(), "☐ Bread\n☐ Milk\n3. ☐ Tea");
        QVERIFY(!reading->document()->find("Bread").charFormat().fontStrikeOut());
        QTest::keyClick(reading, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(reading->document()->find("Bread").charFormat().fontStrikeOut());
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.front().text, "- [x] **Bread**\n- [ ] Milk\n3. [ ] Tea");
        QTest::mouseClick(reading->viewport(), Qt::LeftButton, Qt::NoModifier, center(reading, "Milk"));
        QTRY_VERIFY(source->hasFocus());
    }

    void markdownSyntax()
    {
        const QString source = "***Very good*** __blue__ ~~end~~ ==sun== `**literal**`";
        const auto parsed = Markdown::parse(source);
        QCOMPARE(parsed.text, "Very good blue end sun **literal**");
        QTextDocument doc;
        Markdown::render(&doc, parsed);
        auto style = [&doc](const QString& word) { return doc.find(word).charFormat(); };
        QCOMPARE(style("Very").fontWeight(), int(QFont::Bold));
        QVERIFY(style("Very").fontItalic());
        QVERIFY(style("blue").fontUnderline());
        QVERIFY(style("end").fontStrikeOut());
        QVERIFY(style("sun").background().style() != Qt::NoBrush);
        QVERIFY(style("literal").fontFixedPitch());
        QCOMPARE(Markdown::plainText("**bold and *italic***"), "bold and italic");
        QCOMPARE(Markdown::plainText("\\*text literal\\*"), "*text literal*");
        QCOMPARE(Markdown::plainText("**pending\n\n  * list\n"), "**pending\n\n  • list\n");
        QCOMPARE(Markdown::plainText("<b>text</b>"), "<b>text</b>");
        QCOMPARE(Markdown::plainText("==day==  **😊**"), "day  😊");
    }

    void markdownFocusAndStorage()
    {
        NoteData data;
        data.id = db.createNote();
        data.text = "Buy **milk**\n\n  coffee";
        NoteModel model(data, this);
        NoteWidget window(model);
        EmbeddedNoteWidget preview(model);
        auto* edit = window.findChild<QTextEdit*>();
        auto* reading = edit->findChild<QTextEdit*>("markdownReading");
        auto* title = window.findChild<QLineEdit*>();
        QVERIFY(reading);
        window.show();
        window.activateWindow();
        edit->setFocus();
        QTRY_VERIFY(edit->hasFocus());
        QVERIFY(reading->isHidden());
        QCOMPARE(edit->toPlainText(), data.text);
        edit->moveCursor(QTextCursor::End);
        edit->insertPlainText(" ==today==");
        const auto pos = edit->textCursor().position();
        title->setFocus();
        QTRY_VERIFY(reading->isVisible());
        QCOMPARE(reading->toPlainText(), "Buy milk\n\n  coffee today");
        QCOMPARE(preview.findChild<QTextEdit*>()->toPlainText(), reading->toPlainText());
        QVERIFY(model.data().matches("buy milk"));
        QVERIFY(model.data().matches("**milk**"));
        QVERIFY(model.save());
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.front().text, data.text + " ==today==");
        edit->setFocus();
        QCOMPARE(edit->textCursor().position(), pos);
        edit->undo();
        QCOMPARE(edit->toPlainText(), data.text);
        edit->redo();
        QCOMPARE(edit->toPlainText(), rows.front().text);
        title->setFocus();
        QTest::mouseClick(reading->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(8, 8));
        QTRY_VERIFY(edit->hasFocus());
        QVERIFY(reading->isHidden());
    }

    void markdownClipboardAndScroll()
    {
        QTextEdit edit;
        MarkdownEditor editor(&edit);
        edit.resize(260, 130);
        edit.show();
        edit.activateWindow();
        edit.setFocus();
        QTRY_VERIFY(edit.hasFocus());
        edit.setPlainText("**one** and `**two**`");
        edit.selectAll();
        QMenu menu;
        editor.addActions(&menu);
        QVERIFY(menu.actions().first()->menu());
        QCOMPARE(menu.actions().first()->menu()->actions().size(), 7);
        auto* clipboard = QApplication::clipboard();
        edit.copy();
        QCOMPARE(clipboard->text(), edit.toPlainText());
        menu.actions().at(1)->trigger();
        QCOMPARE(clipboard->text(), "one and **two**");
        clipboard->setText("==text==");
        menu.actions().at(2)->trigger();
        QCOMPARE(edit.toPlainText(), "text");
        edit.selectAll();
        edit.paste();
        QCOMPARE(edit.toPlainText(), "==text==");
        edit.setPlainText(QString("**line**\n").repeated(100));
        edit.verticalScrollBar()->setValue(160);
        const int scroll = edit.verticalScrollBar()->value();
        QVERIFY(scroll > 0);
        edit.clearFocus();
        auto* reading = edit.findChild<QTextEdit*>("markdownReading");
        QVERIFY(reading && reading->isVisible());
        QCOMPARE(reading->verticalScrollBar()->value(), scroll);
        edit.setFocus();
        QCOMPARE(edit.verticalScrollBar()->value(), scroll);
    }

    void markdownShortcuts()
    {
        NoteData data;
        data.id = db.createNote();
        NoteModel model(data, this);
        NoteWidget window(model);
        auto* edit = window.findChild<QTextEdit*>();
        window.show();
        window.activateWindow();
        edit->setFocus();
        QTRY_VERIFY(edit->hasFocus());
        edit->setPlainText("text");
        edit->selectAll();
        QTest::keyClick(edit, Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(edit->toPlainText(), "**text**");
        QTest::keyClick(edit, Qt::Key_I, Qt::ControlModifier);
        QCOMPARE(edit->toPlainText(), "***text***");
        QTest::keyClick(edit, Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(edit->toPlainText(), "*text*");
        QTest::keyClick(edit, Qt::Key_U, Qt::ControlModifier);
        QCOMPARE(edit->toPlainText(), "__*text*__");
        QTest::keyClick(edit, Qt::Key_Backslash, Qt::ControlModifier);
        QCOMPARE(edit->toPlainText(), "text");
        QTest::keyClick(edit, Qt::Key_H, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(edit->toPlainText(), "==text==");
        QTest::keyClick(edit, Qt::Key_H, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(edit->toPlainText(), "text");
        edit->setPlainText("one\n\ntwo");
        edit->selectAll();
        QTest::keyClick(edit, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(edit->toPlainText(), "~~one~~\n\n~~two~~");
        edit->undo();
        QCOMPARE(edit->toPlainText(), "one\n\ntwo");
        edit->clear();
        QTest::keyClick(edit, Qt::Key_E, Qt::ControlModifier);
        QTest::keyClicks(edit, "code");
        QCOMPARE(edit->toPlainText(), "`code`");
    }

    void panelHierarchy()
    {
        const int first = db.createNote();
        const int parent = db.createNote();
        const int other = db.createNote();
        const int second = db.createNote(NoteData{.parentId = parent});
        QVERIFY(db.setParent(first, parent));
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        panel.show();
        auto* groups = panel.findChild<NoteGroupManager*>();
        QMap<int, EmbeddedNoteWidget*> previews;
        for (auto* preview : panel.findChildren<EmbeddedNoteWidget*>())
            previews.insert(preview->id(), preview);
        QCOMPARE(previews.size(), 4);
        auto* root = previews[parent];
        auto* toggle = root->findChild<QPushButton*>("panelGroupButton");
        QVERIFY(toggle && toggle->isVisible());
        QVERIFY(toggle->text().contains("2"));
        auto* layout = root->parentWidget()->layout();
        QCOMPARE(layout->indexOf(previews[first]), layout->indexOf(root) + 1);
        QCOMPARE(layout->indexOf(previews[second]), layout->indexOf(root) + 2);
        QVERIFY(previews[first]->layout()->contentsMargins().left() > 0);
        QVERIFY(previews[other]->findChild<QPushButton*>("panelGroupButton")->isHidden());

        for (auto* model : panel.findChildren<NoteModel*>()) {
            if (model->data().id == second)
                model->setFavorite(true);
            if (model->data().id == other)
                model->setFavorite(true);
        }
        QCOMPARE(layout->indexOf(previews[other]), 0);
        QCOMPARE(layout->indexOf(root), 1);
        QCOMPARE(layout->indexOf(previews[second]), 2);
        QCOMPARE(layout->indexOf(previews[first]), 3);

        toggle->click();
        QVERIFY(previews[first]->isHidden() && previews[second]->isHidden());
        QVERIFY(groups->window(first)->isVisible());
        groups->window(parent)->setRolledUp(true);
        toggle->click();
        QVERIFY(previews[first]->isVisible() && previews[second]->isVisible());
        QVERIFY(groups->window(first)->isHidden());
        toggle->click();
        QVERIFY(groups->setParent(first, 0));
        QVERIFY(previews[first]->isVisible());
        QCOMPARE(previews[first]->layout()->contentsMargins().left(), 0);
        QVERIFY(toggle->text().contains("1"));
        QVERIFY(groups->setParent(first, parent));
        QVERIFY(previews[first]->isHidden());
        QVERIFY(toggle->text().contains("2"));

        QVERIFY(db.deleteNote(parent));
        QVERIFY(QMetaObject::invokeMethod(&panel, "onNoteDeleted", Q_ARG(int, parent)));
        QVERIFY(previews[first]->isVisible() && previews[second]->isVisible());
        QCOMPARE(previews[second]->layout()->contentsMargins().left(), 0);
    }

    void panelSearchRestoresCollapsedGroup()
    {
        const int parent = db.createNote();
        const int child = db.createNote(NoteData{.parentId = parent});
        const int sibling = db.createNote(NoteData{.parentId = parent});
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        rows[0].title = "Project";
        rows[1].title = "Trips";
        rows[1].text = "one\ntwo\nthree\nBuy **Tickets**";
        MainWindow panel(rows);
        panel.show();
        QMap<int, EmbeddedNoteWidget*> previews;
        for (auto* preview : panel.findChildren<EmbeddedNoteWidget*>())
            previews.insert(preview->id(), preview);
        auto* toggle = previews[parent]->findChild<QPushButton*>("panelGroupButton");
        toggle->click();
        auto* search = panel.findChild<QLineEdit*>();
        search->setText("buy tickets");
        QVERIFY(previews[parent]->isVisible());
        QVERIFY(previews[child]->isVisible());
        QVERIFY(previews[sibling]->isHidden());
        QVERIFY(toggle->text().contains("1/2"));
        auto* groups = panel.findChild<NoteGroupManager*>();
        groups->window(child)->findChild<QTextEdit*>()->setPlainText("other text");
        QVERIFY(previews[parent]->isHidden() && previews[child]->isHidden());
        search->setText("project");
        QVERIFY(previews[parent]->isVisible());
        QVERIFY(previews[child]->isHidden());
        search->clear();
        QVERIFY(toggle->isEnabled());
        QVERIFY(previews[child]->isHidden() && previews[sibling]->isHidden());
        toggle->click();
        QVERIFY(previews[child]->isVisible() && previews[sibling]->isVisible());

        SearchDialog dialog;
        dialog.setNotes(rows);
        dialog.findChild<QLineEdit*>()->setText("buy tickets");
        auto* list = dialog.findChild<QListWidget*>();
        QCOMPARE(list->count(), 1);
        auto* result = list->itemWidget(list->item(0));
        QVERIFY(result);
        QCOMPARE(result->findChild<QLabel*>()->text(), "Project › Trips");
        QCOMPARE(result->findChildren<QLabel*>().last()->text(), "one two three Buy Tickets");
    }

    void subnoteMenuAndVisibility()
    {
        const int parent = db.createNote(NoteData{.color = "#90CAF9"});
        const int existing = db.createNote();
        QVERIFY(parent && existing);
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        int created = 0;
        {
            MainWindow panel(rows);
            auto* groups = panel.findChild<NoteGroupManager*>();
            QVERIFY(groups);
            auto* root = groups->window(parent);
            auto* count = root->findChild<QPushButton*>("groupButton");
            QVERIFY(count && count->isHidden());
            root->resize(325, 221);
            QMenu menu;
            root->groupMenuRequested(&menu);
            QCOMPARE(menu.actions().first()->text(), "New subnote");
            menu.actions().first()->trigger();
            QVERIFY(db.loadNotes(rows));
            QCOMPARE(rows.size(), 3u);
            const auto& child = rows.back();
            created = child.id;
            QCOMPARE(child.parentId, parent);
            QCOMPARE(child.color, root->data().color);
            QCOMPARE(QSize(child.width, child.height), QSize(325, 221));
            QVERIFY(count->isVisible());
            QCOMPARE(count->text(), "1");

            QMenu link;
            root->groupMenuRequested(&link);
            auto* candidates = link.actions().at(1)->menu();
            QVERIFY(candidates);
            QCOMPARE(candidates->actions().size(), 1);
            candidates->actions().first()->trigger();
            QCOMPARE(count->text(), "2");
            auto* first = groups->window(existing);
            auto* second = groups->window(created);
            QCOMPARE(first->data().parentId, parent);
            first->close();
            root->setRolledUp(true);
            QVERIFY(second->isHidden());
            root->setRolledUp(false);
            QVERIFY(second->isVisible());
            QVERIFY(first->isHidden());
            root->close();
            QVERIFY(second->isHidden());
            groups->activate(parent);
            QVERIFY(second->isVisible());
            QVERIFY(first->isHidden());
            count->click();
            QVERIFY(second->isHidden());
            QVERIFY(db.loadNotes(rows));
        }
        MainWindow restored(rows);
        auto* groups = restored.findChild<NoteGroupManager*>();
        auto* root = groups->window(parent);
        auto* first = groups->window(existing);
        auto* second = groups->window(created);
        QVERIFY(root->isVisible() && first->isHidden() && second->isHidden());
        auto* count = root->findChild<QPushButton*>("groupButton");
        count->click();
        QVERIFY(second->isVisible() && first->isHidden());
        root->setRolledUp(true);
        groups->activate(existing);
        QVERIFY(first->isVisible() && !root->data().rolledUp);
        QMenu unlink;
        first->groupMenuRequested(&unlink);
        QCOMPARE(unlink.actions().size(), 2);
        QCOMPARE(unlink.actions().last()->text(), "Unlink from parent");
        unlink.actions().last()->trigger();
        QCOMPARE(first->data().parentId, 0);
        QCOMPARE(count->text(), "1");
        second->close();
        QVERIFY(second->isHidden());
        count->click();
        QVERIFY(second->isVisible());
        QVERIFY(groups->setParent(created, 0));
        QVERIFY(count->isHidden());
        QVERIFY(db.loadNotes(rows));
        for (const auto& row : rows)
            QCOMPARE(row.parentId, 0);
    }

    void subnoteConstraintsAndParentDeletion()
    {
        const int root = db.createNote();
        const int child = db.createNote(NoteData{.parentId = root});
        const int other = db.createNote();
        QVERIFY(root && child && other);
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        auto* groups = panel.findChild<NoteGroupManager*>();
        QVERIFY(!groups->setParent(root, root));
        QVERIFY(!groups->setParent(root, other));
        QVERIFY(!groups->setParent(other, child));
        QVERIFY(!groups->setParent(child, other));
        QVERIFY(!db.setParent(other, child));
        QVERIFY(!db.setParent(root, other));
        QVERIFY(!db.createNote(NoteData{.parentId = child}));
        QVERIFY(QSqlQuery().exec("PRAGMA query_only=ON"));
        const bool detached = groups->setParent(child, 0);
        QVERIFY(QSqlQuery().exec("PRAGMA query_only=OFF"));
        QVERIFY(!detached);
        auto* sub = groups->window(child);
        QCOMPARE(sub->data().parentId, root);
        sub->findChild<QTextEdit*>()->setPlainText("Content preserved");
        QVERIFY(sub->save());
        groups->window(root)->setRolledUp(true);
        QVERIFY(sub->isHidden());
        QTimer::singleShot(0, [] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->button(QMessageBox::Yes)->click();
        });
        groups->window(root)->deleteNote();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!groups->window(root));
        QVERIFY(sub->isVisible());
        QCOMPARE(sub->data().parentId, 0);
        QVERIFY(db.loadNotes(rows));
        QCOMPARE(rows.size(), 2u);
        QCOMPARE(rows.front().parentId, 0);
        QCOMPARE(rows.front().text, "Content preserved");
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

    void restoreStackingOrder()
    {
        // The offscreen platform exposes Qt raise requests but has no window manager.
        struct StackObserver : QObject {
            QList<int> order;
            bool eventFilter(QObject* obj, QEvent* event) override
            {
                if (event->type() == QEvent::ZOrderChange) {
                    const int id = static_cast<NoteWidget*>(obj)->id();
                    order.removeOne(id);
                    order.append(id);
                }
                return false;
            }
        } stack;
        const int older = db.createNote();
        const int root = db.createNote();
        const int newer = db.createNote(NoteData{.parentId = root});
        const int separate = db.createNote();
        std::vector<NoteData> rows;
        QVERIFY(db.loadNotes(rows));
        MainWindow panel(rows);
        auto* groups = panel.findChild<NoteGroupManager*>();
        for (const auto& row : rows)
            groups->window(row.id)->installEventFilter(&stack);
        QVERIFY(groups->setParent(older, root));
        auto* parent = groups->window(root);
        auto* toggle = parent->findChild<QPushButton*>("groupButton");
        groups->activate(older);
        QCoreApplication::processEvents();
        toggle->click();
        QVERIFY(groups->window(older)->isHidden());
        stack.order.clear();
        toggle->click();
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({root, newer, separate, older}));

        auto* title = groups->window(newer)->findChild<QLineEdit*>();
        QTest::mouseClick(title, Qt::LeftButton);
        QCoreApplication::processEvents();
        parent->setRolledUp(true);
        stack.order.clear();
        parent->setRolledUp(false);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({root, separate, older, newer}));

        // Selecting a parent must not raise its children over it.
        QTest::mouseClick(parent->findChild<QLineEdit*>(), Qt::LeftButton);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({separate, older, newer, root}));
        groups->activate(older);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({separate, newer, root, older}));
        QTest::mouseClick(toggle, Qt::LeftButton);
        QTest::mouseClick(toggle, Qt::LeftButton);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({separate, newer, root, older}));
        groups->activate(newer);
        parent->close();
        stack.order.clear();
        groups->activate(root);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({separate, older, newer, root}));
        groups->setAllVisible(false);
        stack.order.clear();
        groups->setAllVisible(true);
        QCoreApplication::processEvents();
        QCOMPARE(stack.order, QList<int>({separate, older, newer, root}));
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
