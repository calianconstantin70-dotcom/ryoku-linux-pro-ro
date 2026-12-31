#include "i18n.hpp"
#include "mainwindow.hpp"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QPixmap>
#include <QStringList>
#include <QTextStream>
#include <QTimer>

int main(int argc, char *argv[]) {
    QElapsedTimer bootTimer;
    bootTimer.start();

    QApplication app(argc, argv);
    QLocale::setDefault(QLocale::c());
    app.setApplicationName(QStringLiteral("OmaMotion Pro"));
    app.setOrganizationName(QStringLiteral("OmaTools"));
    app.setApplicationVersion(QStringLiteral("2.0.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/omamotion.svg")));

    omamotion::setLanguage(omamotion::Lang::Ro);

    QString dumpMainPath;
    QString dumpFxPath;
    QString projectPath;

    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &a = args[i];
        if (a == QStringLiteral("--lang") && i + 1 < args.size()) {
            const QString lv = args[++i].toLower();
            omamotion::setLanguage(lv == QStringLiteral("en") ? omamotion::Lang::En : omamotion::Lang::Ro);
        } else if (a == QStringLiteral("--dump-screenshot") && i + 1 < args.size()) {
            dumpMainPath = args[++i];
        } else if (a == QStringLiteral("--dump-fx") && i + 1 < args.size()) {
            dumpFxPath = args[++i];
        } else if (!a.startsWith(QLatin1Char('-')) && projectPath.isEmpty()) {
            projectPath = a;
        }
    }

    omamotion::MainWindow w;
    if (!projectPath.isEmpty()) {
        w.openProjectFile(projectPath);
    }

    if (!dumpMainPath.isEmpty() || !dumpFxPath.isEmpty()) {
        w.resize(1440, 900);
        w.setPlayTime(2.5);
        w.show();
        QTimer::singleShot(180, &w, [&]() {
            if (!dumpMainPath.isEmpty()) {
                QDir().mkpath(QFileInfo(dumpMainPath).absolutePath());
                w.setInspectorTab(0);
                app.processEvents();
                w.grab().save(dumpMainPath, "PNG");
            }
            if (!dumpFxPath.isEmpty()) {
                QDir().mkpath(QFileInfo(dumpFxPath).absolutePath());
                if (!w.project().layers.isEmpty()) {
                    w.selectLayer(w.project().layers.first().id);
                    w.setPlayTime(2.5);
                }
                w.setInspectorTab(1);
                app.processEvents();
                w.grab().save(dumpFxPath, "PNG");
            }
            app.quit();
        });
        return app.exec();
    }

    w.show();
    QTextStream(stdout) << "OmaMotion Pro ready in " << bootTimer.elapsed() << " ms\n";
    return app.exec();
}
