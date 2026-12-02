/**
 * @file scene_viewport_tests.cpp
 * @brief GUI-level regression tests for viewport move/resize interactions.
 */
#include "scene_document.h"
#include "scene_viewport.h"

#include <QApplication>
#include <QMouseEvent>
#include <QTransform>
#include <QtTest>

#include <array>
#include <cmath>

namespace
{
constexpr std::array<int, 8> HandleX = {-1, 0, 1, 1, 1, 0, -1, -1};
constexpr std::array<int, 8> HandleY = {-1, -1, -1, 0, 1, 1, 1, 0};

QTransform objectTransform(const Veyra::SceneViewport& viewport,
                           const Veyra::SceneObject& object)
{
    QTransform transform;
    transform.translate(viewport.width() / 2.0 + object.x,
                        viewport.height() / 2.0 - object.y);
    transform.rotate(-object.rotation);
    transform.scale(object.scaleX, object.scaleY);
    return transform;
}

void sendMouse(QApplication& application, QWidget& widget,
               QEvent::Type type, const QPointF& position,
               Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, position, button, buttons, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

bool near(double actual, double expected)
{
    return std::abs(actual - expected) < 0.001;
}
} // namespace

class SceneViewportTests final : public QObject
{
    Q_OBJECT

private slots:
    void allEightResizeHandlesStayAnchoredWithoutCumulativeDrift();
    void rotatedNonUniformlyScaledResizeUsesOriginalTransform();
};

void SceneViewportTests::allEightResizeHandlesStayAnchoredWithoutCumulativeDrift()
{
    for (int handle = 0; handle < 8; ++handle)
    {
        Veyra::SceneDocument document;
        Veyra::SceneObject& object = document.objects().first();
        object.x = 7.0;
        object.y = -11.0;
        object.width = 100.0;
        object.height = 100.0;

        Veyra::SceneViewport viewport(&document);
        viewport.resize(800, 600);
        viewport.show();
        QApplication::processEvents();
        viewport.setSelectedObject(object.id);

        const QTransform transform = objectTransform(viewport, object);
        const int sx = HandleX[static_cast<std::size_t>(handle)];
        const int sy = HandleY[static_cast<std::size_t>(handle)];
        const QPointF startLocal(sx * object.width / 2.0,
                                 sy * object.height / 2.0);
        const QPointF startScreen = transform.map(startLocal);
        const QPointF firstScreen = transform.map(
            startLocal + QPointF(sx * 5.0, sy * 4.0));
        const QPointF finalScreen = transform.map(
            startLocal + QPointF(sx * 12.0, sy * 9.0));

        const double expectedWidth = 100.0 + (sx == 0 ? 0.0 : 12.0);
        const double expectedHeight = 100.0 + (sy == 0 ? 0.0 : 9.0);
        const QPointF localShift(
            sx == 0 ? 0.0 : (expectedWidth - 100.0) * sx / 2.0,
            sy == 0 ? 0.0 : (expectedHeight - 100.0) * sy / 2.0);
        const QPointF screenShift = transform.map(localShift) - transform.map(QPointF(0, 0));

        sendMouse(*qApp, viewport, QEvent::MouseButtonPress,
                  startScreen, Qt::LeftButton, Qt::LeftButton);
        sendMouse(*qApp, viewport, QEvent::MouseMove,
                  firstScreen, Qt::NoButton, Qt::LeftButton);
        sendMouse(*qApp, viewport, QEvent::MouseMove,
                  finalScreen, Qt::NoButton, Qt::LeftButton);

        QVERIFY2(near(object.width, expectedWidth),
                 qPrintable(QString("Handle %1 produced an unexpected width").arg(handle)));
        QVERIFY2(near(object.height, expectedHeight),
                 qPrintable(QString("Handle %1 produced an unexpected height").arg(handle)));
        QVERIFY2(near(object.x, 7.0 + screenShift.x()),
                 qPrintable(QString("Handle %1 drifted on X").arg(handle)));
        QVERIFY2(near(object.y, -11.0 - screenShift.y()),
                 qPrintable(QString("Handle %1 drifted on Y").arg(handle)));

        sendMouse(*qApp, viewport, QEvent::MouseButtonRelease,
                  finalScreen, Qt::LeftButton, Qt::NoButton);
        viewport.close();
    }
}

void SceneViewportTests::rotatedNonUniformlyScaledResizeUsesOriginalTransform()
{
    Veyra::SceneDocument document;
    Veyra::SceneObject& object = document.objects().first();
    object.x = 17.0;
    object.y = -23.0;
    object.width = 120.0;
    object.height = 80.0;
    object.rotation = 37.0;
    object.scaleX = 1.5;
    object.scaleY = 0.75;

    Veyra::SceneViewport viewport(&document);
    viewport.resize(800, 600);
    viewport.show();
    QApplication::processEvents();
    viewport.setSelectedObject(object.id);

    constexpr int handle = 4; // Bottom-right corner.
    const QTransform transform = objectTransform(viewport, object);
    const QPointF startLocal(object.width / 2.0, object.height / 2.0);
    const QPointF startScreen = transform.map(startLocal);
    const QPointF firstScreen = transform.map(startLocal + QPointF(8.0, 6.0));
    const QPointF finalScreen = transform.map(startLocal + QPointF(20.0, 15.0));

    const double expectedWidth = 140.0;
    const double expectedHeight = 95.0;
    const QPointF localShift((expectedWidth - 120.0) / 2.0,
                             (expectedHeight - 80.0) / 2.0);
    const QPointF screenShift = transform.map(localShift) - transform.map(QPointF(0, 0));

    sendMouse(*qApp, viewport, QEvent::MouseButtonPress,
              startScreen, Qt::LeftButton, Qt::LeftButton);
    sendMouse(*qApp, viewport, QEvent::MouseMove,
              firstScreen, Qt::NoButton, Qt::LeftButton);
    sendMouse(*qApp, viewport, QEvent::MouseMove,
              finalScreen, Qt::NoButton, Qt::LeftButton);

    QVERIFY(near(object.width, expectedWidth));
    QVERIFY(near(object.height, expectedHeight));
    QVERIFY(near(object.x, 17.0 + screenShift.x()));
    QVERIFY(near(object.y, -23.0 - screenShift.y()));

    sendMouse(*qApp, viewport, QEvent::MouseButtonRelease,
              finalScreen, Qt::LeftButton, Qt::NoButton);
}

QTEST_MAIN(SceneViewportTests)
#include "scene_viewport_tests.moc"
