#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow w;
    w.setWindowTitle("LCP Holiday Lighting Schedule & Billing");
    w.show();

    return app.exec();
}
