/**
 * @file dock_panel_tests.cpp
 * @brief Regression tests for dock controls, layout, and panel state.
 */
#include "editor_main_window.h"

#include <QAction>
#include <QBoxLayout>
#include <QCoreApplication>
#include <QDockWidget>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest>

#include <array>
#include <utility>

namespace
{
struct PanelCase
{
    const char* dockObjectName;
    const char* toggleActionName;
};

constexpr std::array<PanelCase, 5> kPanels = {{
    {"InspectorDock", "TogglePanel_InspectorDock"},
    {"SceneHierarchyDock", "TogglePanel_SceneHierarchyDock"},
    {"AssetBrowserDock", "TogglePanel_AssetBrowserDock"},
    {"OutputDock", "TogglePanel_OutputDock"},
    {"RecentUploadsDock", "TogglePanel_RecentUploadsDock"}
}};

QDockWidget* findDock(Veyra::EditorMainWindow& window, const char* objectName)
{
    return window.findChild<QDockWidget*>(QString::fromLatin1(objectName));
}

QAction* findToggle(Veyra::EditorMainWindow& window, const char* objectName)
{
    return window.findChild<QAction*>(QString::fromLatin1(objectName));
}

QToolButton* findDockButton(Veyra::EditorMainWindow& window,
                            const char* dockObjectName, const char* suffix)
{
    return window.findChild<QToolButton*>(
        QString::fromLatin1(dockObjectName) + QString::fromLatin1(suffix));
}
}

class DockPanelTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void allPanelsHaveConsistentDockControlsAndMenuActions();
    void everyPanelCanFloatAndRedock();
    void everyPanelHasWorkingMinimizeMaximizeRestoreAndCloseControls();
    void everyPanelCanBePlacedInAllFourDockAreas();
    void inspectorContentsAdaptToDockAreaAndFloatingState();
    void savedPanelVisibilityAndDockAreaRestoreAfterRestart();
    void resetLayoutRestoresAllPanelsToDefaultAreas();

private:
    QTemporaryDir m_settingsDirectory;
    void clearSettings();
};

void DockPanelTests::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       m_settingsDirectory.path());
    QCoreApplication::setOrganizationName(QStringLiteral("Veyra Dock Tests"));
    QCoreApplication::setApplicationName(QStringLiteral("Veyra Editor"));
}

void DockPanelTests::init()
{
    clearSettings();
}

void DockPanelTests::clearSettings()
{
    QSettings settings;
    settings.clear();
    settings.sync();
}

void DockPanelTests::allPanelsHaveConsistentDockControlsAndMenuActions()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    QMenu* panelsMenu = window.findChild<QMenu*>(QStringLiteral("PanelsMenu"));
    QVERIFY(panelsMenu != nullptr);

    for (const PanelCase& panel : kPanels)
    {
        QDockWidget* dock = findDock(window, panel.dockObjectName);
        QVERIFY2(dock != nullptr, panel.dockObjectName);
        QVERIFY(dock->features().testFlag(QDockWidget::DockWidgetClosable));
        QVERIFY(dock->features().testFlag(QDockWidget::DockWidgetMovable));
        QVERIFY(dock->features().testFlag(QDockWidget::DockWidgetFloatable));
        QCOMPARE(dock->allowedAreas(), Qt::AllDockWidgetAreas);

        QAction* toggle = findToggle(window, panel.toggleActionName);
        QVERIFY2(toggle != nullptr, panel.toggleActionName);
        QVERIFY(toggle->isCheckable());
        QVERIFY(panelsMenu->actions().contains(toggle));
        QCOMPARE(toggle->isChecked(), dock->isVisible());

        toggle->trigger();
        QCoreApplication::processEvents();
        QVERIFY(!dock->isVisible());
        QVERIFY(!toggle->isChecked());

        toggle->trigger();
        QCoreApplication::processEvents();
        QVERIFY(dock->isVisible());
        QVERIFY(toggle->isChecked());
    }
}

void DockPanelTests::everyPanelCanFloatAndRedock()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    for (const PanelCase& panel : kPanels)
    {
        QDockWidget* dock = findDock(window, panel.dockObjectName);
        QVERIFY2(dock != nullptr, panel.dockObjectName);

        window.addDockWidget(Qt::RightDockWidgetArea, dock);
        QCoreApplication::processEvents();
        QCOMPARE(window.dockWidgetArea(dock), Qt::RightDockWidgetArea);

        dock->setFloating(true);
        QCoreApplication::processEvents();
        QVERIFY(dock->isFloating());

        dock->setFloating(false);
        window.addDockWidget(Qt::TopDockWidgetArea, dock);
        QCoreApplication::processEvents();
        QVERIFY(!dock->isFloating());
        QCOMPARE(window.dockWidgetArea(dock), Qt::TopDockWidgetArea);
    }
}

void DockPanelTests::everyPanelHasWorkingMinimizeMaximizeRestoreAndCloseControls()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    for (const PanelCase& panel : kPanels)
    {
        QDockWidget* dock = findDock(window, panel.dockObjectName);
        QVERIFY2(dock != nullptr, panel.dockObjectName);
        QVERIFY(dock->titleBarWidget() != nullptr);

        QWidget* content = dock->widget();
        QVERIFY(content != nullptr);
        auto* minimize = findDockButton(window, panel.dockObjectName, "CollapseButton");
        auto* maximize = findDockButton(window, panel.dockObjectName, "MaximizeButton");
        auto* close = findDockButton(window, panel.dockObjectName, "CloseButton");
        QVERIFY(minimize != nullptr);
        QVERIFY(maximize != nullptr);
        QVERIFY(close != nullptr);

        minimize->click();
        QCoreApplication::processEvents();
        QVERIFY(content->isHidden());
        QCOMPARE(minimize->text(), QStringLiteral("+"));
        minimize->click();
        QCoreApplication::processEvents();
        QVERIFY(!content->isHidden());
        QCOMPARE(minimize->text(), QStringLiteral("−"));

        const Qt::DockWidgetArea originalArea = window.dockWidgetArea(dock);
        maximize->click();
        QCoreApplication::processEvents();
        QVERIFY(dock->isFloating());
        QCOMPARE(maximize->text(), QStringLiteral("↙"));
        maximize->click();
        QCoreApplication::processEvents();
        QVERIFY(!dock->isFloating());
        QCOMPARE(window.dockWidgetArea(dock), originalArea);
        QCOMPARE(maximize->text(), QStringLiteral("□"));

        close->click();
        QCoreApplication::processEvents();
        QVERIFY(!dock->isVisible());
        QAction* toggle = findToggle(window, panel.toggleActionName);
        QVERIFY(toggle != nullptr);
        toggle->trigger();
        QCoreApplication::processEvents();
        QVERIFY(dock->isVisible());
    }
}

void DockPanelTests::everyPanelCanBePlacedInAllFourDockAreas()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    const std::array<std::pair<const char*, Qt::DockWidgetArea>, 4> areas = {{
        {"Left", Qt::LeftDockWidgetArea},
        {"Right", Qt::RightDockWidgetArea},
        {"Top", Qt::TopDockWidgetArea},
        {"Bottom", Qt::BottomDockWidgetArea}
    }};

    for (const PanelCase& panel : kPanels)
    {
        QDockWidget* dock = findDock(window, panel.dockObjectName);
        QVERIFY2(dock != nullptr, panel.dockObjectName);
        for (const auto& area : areas)
        {
            const QString actionName = QStringLiteral("DockPanel_%1_%2")
                .arg(QString::fromLatin1(panel.dockObjectName),
                     QString::fromLatin1(area.first));
            QAction* action = window.findChild<QAction*>(actionName);
            QVERIFY2(action != nullptr, qPrintable(actionName));
            action->trigger();
            QCoreApplication::processEvents();
            QVERIFY(!dock->isFloating());
            QCOMPARE(window.dockWidgetArea(dock), area.second);
        }
    }
}

void DockPanelTests::inspectorContentsAdaptToDockAreaAndFloatingState()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    QDockWidget* inspector = findDock(window, "InspectorDock");
    QVERIFY(inspector != nullptr);
    QBoxLayout* layout = window.findChild<QBoxLayout*>(
        QStringLiteral("InspectorTransformLayout"));
    QVERIFY(layout != nullptr);

    QCOMPARE(layout->direction(), QBoxLayout::LeftToRight);

    window.addDockWidget(Qt::RightDockWidgetArea, inspector);
    QCoreApplication::processEvents();
    QCOMPARE(layout->direction(), QBoxLayout::TopToBottom);

    window.addDockWidget(Qt::LeftDockWidgetArea, inspector);
    QCoreApplication::processEvents();
    QCOMPARE(layout->direction(), QBoxLayout::TopToBottom);

    window.addDockWidget(Qt::BottomDockWidgetArea, inspector);
    QCoreApplication::processEvents();
    QCOMPARE(layout->direction(), QBoxLayout::LeftToRight);

    inspector->setFloating(true);
    QCoreApplication::processEvents();
    QCOMPARE(layout->direction(), QBoxLayout::TopToBottom);

    inspector->setFloating(false);
    window.addDockWidget(Qt::TopDockWidgetArea, inspector);
    QCoreApplication::processEvents();
    QCOMPARE(layout->direction(), QBoxLayout::LeftToRight);
}

void DockPanelTests::savedPanelVisibilityAndDockAreaRestoreAfterRestart()
{
    {
        Veyra::EditorMainWindow firstWindow;
        firstWindow.show();
        QCoreApplication::processEvents();

        QDockWidget* inspector = findDock(firstWindow, "InspectorDock");
        QDockWidget* output = findDock(firstWindow, "OutputDock");
        QVERIFY(inspector != nullptr);
        QVERIFY(output != nullptr);

        firstWindow.addDockWidget(Qt::RightDockWidgetArea, inspector);
        QAction* outputToggle = findToggle(firstWindow, "TogglePanel_OutputDock");
        QVERIFY(outputToggle != nullptr);
        outputToggle->trigger();
        QCoreApplication::processEvents();
        QVERIFY(!output->isVisible());

        QVERIFY(firstWindow.close());
    }

    {
        Veyra::EditorMainWindow restoredWindow;
        QDockWidget* inspector = findDock(restoredWindow, "InspectorDock");
        QDockWidget* output = findDock(restoredWindow, "OutputDock");
        QAction* outputToggle = findToggle(restoredWindow, "TogglePanel_OutputDock");
        QVERIFY(inspector != nullptr);
        QVERIFY(output != nullptr);
        QVERIFY(outputToggle != nullptr);

        QCOMPARE(restoredWindow.dockWidgetArea(inspector), Qt::RightDockWidgetArea);
        QVERIFY(!output->isVisible());
        QVERIFY(!outputToggle->isChecked());

        restoredWindow.show();
        QCoreApplication::processEvents();
        QVERIFY(!output->isVisible());
    }
}

void DockPanelTests::resetLayoutRestoresAllPanelsToDefaultAreas()
{
    Veyra::EditorMainWindow window;
    window.show();
    QCoreApplication::processEvents();

    QDockWidget* inspector = findDock(window, "InspectorDock");
    QDockWidget* hierarchy = findDock(window, "SceneHierarchyDock");
    QVERIFY(inspector != nullptr);
    QVERIFY(hierarchy != nullptr);

    window.addDockWidget(Qt::RightDockWidgetArea, inspector);
    hierarchy->hide();

    QAction* reset = window.findChild<QAction*>(
        QStringLiteral("ResetEditorLayoutAction"));
    QVERIFY(reset != nullptr);
    reset->trigger();
    QCoreApplication::processEvents();

    QCOMPARE(window.dockWidgetArea(inspector), Qt::TopDockWidgetArea);
    QCOMPARE(window.dockWidgetArea(hierarchy), Qt::LeftDockWidgetArea);
    QVERIFY(inspector->isVisible());
    QVERIFY(hierarchy->isVisible());

    for (const PanelCase& panel : kPanels)
    {
        QAction* toggle = findToggle(window, panel.toggleActionName);
        QVERIFY(toggle != nullptr);
        QVERIFY(toggle->isChecked());
    }
}

QTEST_MAIN(DockPanelTests)
#include "dock_panel_tests.moc"
