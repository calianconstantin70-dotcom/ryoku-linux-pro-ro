#include "i18n.hpp"
#include "mainwindow.hpp"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OmaMotion"));
    app.setOrganizationName(QStringLiteral("OmaTools"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/omamotion.svg")));

    omamotion::setLanguage(omamotion::Lang::Ro);

    omamotion::MainWindow w;
    if (argc > 1) {
        w.openProjectFile(QString::fromLocal8Bit(argv[1]));
    }
    w.show();
    return app.exec();
}
