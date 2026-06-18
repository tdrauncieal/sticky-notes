#include <QApplication>

#include "MainWindow.h"
#include "Database.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    if(!Database::instance().open())
        return -1;

    MainWindow w;
    w.show();

    return app.exec();
}
