#include "app/MainWindow.hpp"
#include "app/StudioTheme.hpp"

#include <QApplication>
#include <QIcon>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SculptForge"));
    QApplication::setApplicationVersion(QStringLiteral(SCULPTFORGE_VERSION));
    QApplication::setOrganizationName(QStringLiteral("SculptForge"));

    const QIcon appIcon(QStringLiteral(":/icons/resources/sculptforge_icon.png"));
    app.setWindowIcon(appIcon);

    sculptforge::applyStudioTheme(app);

    sculptforge::MainWindow window;
    window.setWindowIcon(appIcon);
    window.show();

    return app.exec();
}
