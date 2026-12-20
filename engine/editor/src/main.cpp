#include "editor_main_window.h"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QGradient>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QSplashScreen>
#include <QSvgRenderer>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName("Veyra Editor");
    QCoreApplication::setOrganizationName("Veyra Engine");
    QCoreApplication::setApplicationVersion("0.1.0");

    const QIcon veyraIcon(":/branding/veyra-icon.svg");
    application.setWindowIcon(veyraIcon);

    // Show the branded startup screen before the editor constructs its panels.
    // The SVG remains transparent; the splash supplies its own presentation background.
    QPixmap splashPixmap(640, 360);
    splashPixmap.fill(Qt::transparent);
    {
        QPainter painter(&splashPixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QLinearGradient background(0.0, 0.0, 640.0, 360.0);
        background.setColorAt(0.0, QColor("#18264D"));
        background.setColorAt(1.0, QColor("#080F25"));
        painter.fillRect(splashPixmap.rect(), background);

        QSvgRenderer logo(QStringLiteral(":/branding/veyra-icon.svg"));
        if (logo.isValid())
            logo.render(&painter, QRectF(256.0, 42.0, 128.0, 128.0));

        painter.setPen(QColor("#F2F8FF"));
        QFont titleFont("Segoe UI", 28, QFont::DemiBold);
        painter.setFont(titleFont);
        painter.drawText(QRectF(0.0, 184.0, 640.0, 48.0),
                         Qt::AlignHCenter | Qt::AlignVCenter, "VEYRA");

        painter.setPen(QColor("#91A9CE"));
        QFont subtitleFont("Segoe UI", 10, QFont::Medium);
        painter.setFont(subtitleFont);
        painter.drawText(QRectF(0.0, 229.0, 640.0, 28.0),
                         Qt::AlignHCenter | Qt::AlignVCenter, "2D GAME ENGINE");
    }

    QSplashScreen splash(splashPixmap);
    splash.setWindowFlag(Qt::WindowStaysOnTopHint);
    splash.show();
    splash.showMessage("Preparing your workspace...",
                       Qt::AlignHCenter | Qt::AlignBottom,
                       QColor("#B7F4FF"));
    application.processEvents();

    Veyra::EditorMainWindow mainWindow;
    mainWindow.setWindowIcon(veyraIcon);
    mainWindow.show();
    splash.finish(&mainWindow);

    return application.exec();
}
