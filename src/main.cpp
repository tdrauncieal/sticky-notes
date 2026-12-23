#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QApplication>
#include <QCommandLineParser>

#include "MainWindow.h"
#include "Database.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    const QLocale locale = QLocale::system();
    QTranslator qtTranslator;
    QTranslator appTranslator;
    if (appTranslator.load(locale, "sticky-notes", "_",
                           QCoreApplication::applicationDirPath() + "/translations")) {
        if (qtTranslator.load(locale, "qtbase", "_", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            app.installTranslator(&qtTranslator);
        app.installTranslator(&appTranslator);
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption dbDirOption(
        QStringList{"d", "db-dir"},
        QCoreApplication::translate("main", "Directory containing notes.db. Created if necessary."),
        "directory");
    parser.addOption(dbDirOption);
    parser.process(app);

    if (parser.isSet(dbDirOption) && parser.value(dbDirOption).isEmpty()) {
        qCritical("--db-dir requires a non-empty directory path.");
        return 1;
    }

    if (!Database::instance().open(parser.value(dbDirOption)))
        return 1;

    std::vector<NoteData> notes;
    if (!Database::instance().loadNotes(notes))
        return 1;

    MainWindow w(notes);

    if (w.isInitiallyVisible())
        w.show();

    return app.exec();
}
