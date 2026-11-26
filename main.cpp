#include "mainwindow.h"
#include "projectcontroller.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    ProjectController projectController(&w);
    w.show();
    return QApplication::exec();
}
