#include "app/MainWindow.hpp"
#include "app/StudioTheme.hpp"

#include <QApplication>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SculptForge"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("SculptForge"));

    sculptforge::applyStudioTheme(app);

    sculptforge::MainWindow window;
    window.show();

    return app.exec();
}
