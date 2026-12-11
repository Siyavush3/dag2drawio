// SPDX-License-Identifier: MIT
// dag2drawio desktop application (Qt Widgets).
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <cstdio>

#include "app.hpp"
#include "i18n.hpp"
#include "mainwindow.hpp"

int main(int argc, char** argv) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication app(argc, argv);
    QApplication::setOrganizationName("dag2drawio");
    QApplication::setApplicationName("dag2drawio");
    QApplication::setApplicationVersion(QString::fromUtf8(d2d::kVersion));
    QApplication::setWindowIcon(QIcon(":/dag2drawio/app.png"));

    QSettings settings;
    QString lang = settings.value("language").toString();
    if (lang == "ru") gui::setLanguage(gui::Lang::Ru);
    else if (lang == "en") gui::setLanguage(gui::Lang::En);
    else gui::setLanguage(gui::systemLanguage());

    QStringList args = QApplication::arguments();
    args.removeFirst();
    // --lang ru|en sets the interface language for this run.
    int langPos = args.indexOf("--lang");
    if (langPos >= 0 && langPos + 1 < args.size()) {
        gui::setLanguage(args.at(langPos + 1) == "ru" ? gui::Lang::Ru : gui::Lang::En);
        args.removeAt(langPos + 1);
        args.removeAt(langPos);
    }
    if (!args.isEmpty() && (args.first() == "--version" || args.first() == "-v")) {
        std::printf("dag2drawio %s\n", d2d::kVersion);
        return 0;
    }
    // dag2drawio-gui --self-test <output> <input>...   (automatic test, no window is shown)
    if (!args.isEmpty() && args.first() == "--self-test") {
        if (args.size() < 3) {
            std::fprintf(stderr, "usage: dag2drawio-gui --self-test <output> <input>...\n");
            return 2;
        }
        // Start from the default settings, not from the ones the user saved.
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           QDir::temp().filePath("dag2drawio-self-test-defaults"));
        gui::MainWindow w;
        QString output = args.at(1);
        return w.selfTest(args.mid(2), output);
    }

    gui::MainWindow w;
    w.show();
    // Paths from the command line (for example from the Explorer context menu) are processed at once.
    QStringList paths;
    for (const auto& a : args) {
        if (!a.startsWith("--")) paths << a;
    }
    if (!paths.isEmpty()) {
        w.addInputs(paths);
        QTimer::singleShot(200, &w, [&w]() { w.startGeneration(); });
    }
    return QApplication::exec();
}
