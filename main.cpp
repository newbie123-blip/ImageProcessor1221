#include "imageprocessor.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("ImageProcessor");
    app.setOrganizationName("QtImageProject");

    ImageProcessor window;
    window.show();

    return app.exec();
}
