/**
 * @file scene_viewport_tests.cpp
 * @brief Qt interaction tests for direct viewport resizing.
 */
#include "scene_document.h"
#include "scene_viewport.h"

#include <QApplication>
#include <QLineF>
#include <QList>
#include <QMouseEvent>
#include <QTransform>
#include <QtTest>

#include <array>
#include <cmath>

namespace
{
constexpr std::array<int, 8> HandleX = {-1, 0, 1, 1, 1, 0, -1, -1};
constexpr std::array<int, 8> HandleY = {-1, -1, -1, 0, 1, 1, 1, 0};

QTransform objectTransform(const QWidget& viewport, const Veyra::SceneObject& object)
{
    QTransform transform;
    transform.translate(viewport.width() / 2.0 + object.x,
                        viewport.height() / 2.0 - object.y);
    transform.rotate(-object.rotation);
    transform.scale(object.scaleX, object.scaleY);
    return transform;
}

QPointF handleLocalPosition(const Veyra::SceneObject& object, int handle)
{
    return QPointF(HandleX[static_cast<std::size_t>(handle)] * object.width / 2.0,
                   HandleY[static_cast<std::size_t>(handle)] * object.height / 2.0);
}

QPointF globalPosition(QWidget& widget, const QPointF& localPosition)
{
    const QPoint integralPosition = localPosition.toPoint();
    return QPointF(widget.mapToGlobal(integralPosition)) +
           (localPosition - QPointF(integralPosition));
}

void sendMousePress(QWidget& widget, const QPointF& position)
{
    QMouseEvent event(QEvent::MouseButtonPress, position, globalPosition(widget, position),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

void sendMouseMove(QWidget& widget, const QPointF& position)
{
    QMouseEvent event(QEvent::MouseMove, position, globalPosition(widget, position),
                      Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

void sendMouseRelease(QWidget& widget, const QPointF& position)
{
    QMouseEvent event(QEvent::MouseButtonRelease, position, globalPosition(widget, position),
                      Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

bool pointsNear(const QPointF& left, const QPointF& right, double tolerance = 0.02)
{
    return QLineF(left, right).length() <= tolerance;
}
} // namespace

class SceneViewportTests final : public QObject
{
    Q_OBJECT

private slots:
    void resizePreservesOppositeAnchor_data();
    void resizePreservesOppositeAnchor();
    void finalGeometryDoesNotDependOnMouseEventCount();
    void minimumSizeClampPreservesOppositeAnchor();
};

void SceneViewportTests::resizePreservesOppositeAnchor_data()
{
    QTest::addColumn<QString>("shape");
    QTest::addColumn<int>("handle");

    const std::array<QString, 4> shapes = {
        QStringLiteral("rectangle"),
        QStringLiteral("circle"),
        QStringLiteral("triangle"),
        QStringLiteral("sprite")
    };

    for (const QString& shape : shapes)
    {
        for (int handle = 0; handle < 8; ++handle)
        {
            const QByteArray row = shape.toUtf8() + '-' + QByteArray::number(handle);
            QTest::newRow(row.constData()) << shape << handle;
        }
    }
}

void SceneViewportTests::resizePreservesOppositeAnchor()
{
    QFETCH(QString, shape);
    QFETCH(int, handle);

    Veyra::SceneDocument document;
    Veyra::SceneObject& object = document.objects().first();
    object.shape = shape;
    object.x = 21.0;
    object.y = -17.0;
    object.width = 100.0;
    object.height = 80.0;
    object.rotation = 31.0;
    object.scaleX = 1.4;
    object.scaleY = 0.7;

    Veyra::SceneViewport viewport(&document);
    viewport.setFixedSize(640, 480);
    viewport.setSelectedObject(object.id);
    viewport.show();
    QApplication::processEvents();

    const int sx = HandleX[static_cast<std::size_t>(handle)];
    const int sy = HandleY[static_cast<std::size_t>(handle)];
    const QTransform startingTransform = objectTransform(viewport, object);
    const QPointF startLocal = handleLocalPosition(object, handle);
    const QPointF startScreen = startingTransform.map(startLocal);
    const QPointF anchorLocal(sx == 0 ? 0.0 : -sx * object.width / 2.0,
                              sy == 0 ? 0.0 : -sy * object.height / 2.0);
    const QPointF anchorBefore = startingTransform.map(anchorLocal);

    int changeNotifications = 0;
    viewport.setObjectChangedCallback([&changeNotifications]()
    {
        ++changeNotifications;
    });

    sendMousePress(viewport, startScreen);
    const QPointF localDelta(sx * 24.0, sy * 18.0);
    const QPointF endScreen = startingTransform.map(startLocal + localDelta);
    sendMouseMove(viewport, endScreen);
    sendMouseRelease(viewport, endScreen);

    const double expectedWidth = sx == 0 ? 100.0 : 124.0;
    const double expectedHeight = sy == 0 ? 80.0 : 98.0;
    QVERIFY2(std::abs(object.width - expectedWidth) < 0.0001,
             "The dragged handle did not produce the expected width.");
    QVERIFY2(std::abs(object.height - expectedHeight) < 0.0001,
             "The dragged handle did not produce the expected height.");

    const QPointF anchorAfterLocal(
        sx == 0 ? 0.0 : -sx * object.width / 2.0,
        sy == 0 ? 0.0 : -sy * object.height / 2.0);
    const QPointF anchorAfter = objectTransform(viewport, object).map(anchorAfterLocal);
    QVERIFY2(pointsNear(anchorAfter, anchorBefore),
             "The opposite edge/corner moved during resize.");
    QVERIFY(changeNotifications > 0);
    QVERIFY(document.isModified());
}

void SceneViewportTests::finalGeometryDoesNotDependOnMouseEventCount()
{
    const auto performResize = [](const QList<QPointF>& deltas)
    {
        Veyra::SceneDocument document;
        Veyra::SceneObject& object = document.objects().first();
        object.x = -43.0;
        object.y = 29.0;
        object.width = 110.0;
        object.height = 90.0;
        object.rotation = 27.0;
        object.scaleX = 1.6;
        object.scaleY = 0.65;

        Veyra::SceneViewport viewport(&document);
        viewport.setFixedSize(640, 480);
        viewport.setSelectedObject(object.id);
        viewport.show();
        QApplication::processEvents();

        constexpr int handle = 0;
        const QTransform startingTransform = objectTransform(viewport, object);
        const QPointF startLocal = handleLocalPosition(object, handle);
        const QPointF startScreen = startingTransform.map(startLocal);
        sendMousePress(viewport, startScreen);

        QPointF finalScreen = startScreen;
        for (const QPointF& delta : deltas)
        {
            finalScreen = startingTransform.map(startLocal + delta);
            sendMouseMove(viewport, finalScreen);
        }
        sendMouseRelease(viewport, finalScreen);

        return std::array<double, 4>{
            object.x, object.y, object.width, object.height
        };
    };

    const std::array<double, 4> singleMove = performResize({QPointF(-36.0, -24.0)});
    const std::array<double, 4> multipleMoves = performResize({
        QPointF(-12.0, -8.0),
        QPointF(-23.0, -15.0),
        QPointF(-36.0, -24.0)
    });

    for (std::size_t index = 0; index < singleMove.size(); ++index)
        QVERIFY2(std::abs(singleMove[index] - multipleMoves[index]) < 0.0001,
                 "Resize result changed when the OS delivered intermediate mouse events.");
}

void SceneViewportTests::minimumSizeClampPreservesOppositeAnchor()
{
    Veyra::SceneDocument document;
    Veyra::SceneObject& object = document.objects().first();
    object.x = 14.0;
    object.y = -11.0;
    object.width = 100.0;
    object.height = 80.0;
    object.rotation = 19.0;
    object.scaleX = 1.3;
    object.scaleY = 0.8;

    Veyra::SceneViewport viewport(&document);
    viewport.setFixedSize(640, 480);
    viewport.setSelectedObject(object.id);
    viewport.show();
    QApplication::processEvents();

    constexpr int handle = 7; // left edge, opposite anchor is the right edge.
    const QTransform startingTransform = objectTransform(viewport, object);
    const QPointF startLocal = handleLocalPosition(object, handle);
    const QPointF startScreen = startingTransform.map(startLocal);
    const QPointF anchorBefore = startingTransform.map(QPointF(object.width / 2.0, 0.0));

    sendMousePress(viewport, startScreen);
    const QPointF endScreen = startingTransform.map(startLocal + QPointF(150.0, 0.0));
    sendMouseMove(viewport, endScreen);
    sendMouseRelease(viewport, endScreen);

    QVERIFY(std::abs(object.width - 10.0) < 0.0001);
    QVERIFY(std::abs(object.height - 80.0) < 0.0001);
    const QPointF anchorAfter = objectTransform(viewport, object).map(QPointF(object.width / 2.0, 0.0));
    QVERIFY2(pointsNear(anchorAfter, anchorBefore),
             "Minimum-size clamping moved the opposite edge.");
}

QTEST_MAIN(SceneViewportTests)
#include "scene_viewport_tests.moc"
