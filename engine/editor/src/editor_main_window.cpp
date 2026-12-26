/**
 * @file editor_main_window.cpp
 * @brief Connects scene hierarchy, inspector, viewport and file operations.
 *
 * The SceneDocument is the single source of truth. The hierarchy and inspector
 * never own scene data: they edit records by stable object ID.
 */
#include "editor_main_window.h"
#include "scene_document.h"
#include "scene_viewport.h"

#include <QAction>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QDoubleSpinBox>
#include <QBoxLayout>
#include <QGridLayout>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QImage>
#include <QPixmap>
#include <QIcon>
#include <QColor>
#include <QColorDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QProcess>
#include <QMessageBox>
#include <QStatusBar>
#include <QStringList>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QWidget>
#include <QSignalBlocker>
#include <array>

namespace Veyra
{
EditorMainWindow::EditorMainWindow(QWidget* parent)
    : QMainWindow(parent), m_document(std::make_unique<SceneDocument>())
{
    setObjectName("VeyraEditorMainWindow");
    setDockOptions(QMainWindow::AnimatedDocks |
                   QMainWindow::AllowNestedDocks |
                   QMainWindow::AllowTabbedDocks);
    // Give top/bottom docks the corners so horizontal panels can span the
    // workspace instead of being squeezed between the side-dock corners.
    setCorner(Qt::TopLeftCorner, Qt::TopDockWidgetArea);
    setCorner(Qt::TopRightCorner, Qt::TopDockWidgetArea);
    setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
    resize(1440, 900);
    setMinimumSize(1000, 650);
    m_sceneViewport = new SceneViewport(m_document.get(), this);
    setCentralWidget(m_sceneViewport);
    createMenus();
    createToolbar();
    createDockPanels();

    m_sceneViewport->setSelectionChangedCallback([this](const QString& id)
    {
        selectObject(id);
        for (int i = 0; i < m_hierarchy->topLevelItemCount(); ++i)
        {
            auto* item = m_hierarchy->topLevelItem(i);
            if (item->data(0, Qt::UserRole).toString() == id)
            {
                m_hierarchy->setCurrentItem(item);
                break;
            }
        }
    });
    m_sceneViewport->setObjectChangedCallback([this]()
    {
        refreshInspector();
        updateWindowTitle();
    });

    refreshHierarchy();
    refreshRecentUploads();
    updateWindowTitle();
    statusBar()->showMessage("Ready — add objects, import sprites, select them, and drag them in the 2D scene.");
}

EditorMainWindow::~EditorMainWindow() = default;

void EditorMainWindow::closeEvent(QCloseEvent* event)
{
    if (!confirmDiscardChanges())
    {
        event->ignore();
        return;
    }
    stopRuntime();
    // Do not persist a temporary maximized floating panel as the workspace.
    restoreMaximizedDock();
    QSettings settings;
    settings.setValue(QStringLiteral("editor/windowGeometry"), saveGeometry());
    settings.setValue(QStringLiteral("editor/windowState"), saveState(2));
    event->accept();
}

void EditorMainWindow::createMenus()
{
    QMenu* file = menuBar()->addMenu("&File");
    QAction* newSceneAction = file->addAction("New Scene");
    newSceneAction->setShortcut(QKeySequence::New);
    connect(newSceneAction, &QAction::triggered, this, [this]() { newScene(); });

    QAction* openSceneAction = file->addAction("Open Scene...");
    openSceneAction->setShortcut(QKeySequence::Open);
    connect(openSceneAction, &QAction::triggered, this, [this]() { openScene(); });

    QAction* saveSceneAction = file->addAction("Save Scene");
    saveSceneAction->setShortcut(QKeySequence::Save);
    connect(saveSceneAction, &QAction::triggered, this, [this]() { (void)saveScene(); });

    QAction* saveAsAction = file->addAction("Save Scene As...");
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this]() { (void)saveSceneAs(); });
    QAction* importSpriteAction = file->addAction("Import Sprite...");
    connect(importSpriteAction, &QAction::triggered, this, [this]() { importSprite(); });
    file->addSeparator();
    connect(file->addAction("E&xit"), &QAction::triggered, this, &QWidget::close);

    QMenu* edit = menuBar()->addMenu("&Edit");
    QAction* addObjectAction = edit->addAction("Add Object");
    addObjectAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    connect(addObjectAction, &QAction::triggered, this, [this]() { addSceneObject(); });

    QAction* deleteObjectAction = edit->addAction("Delete Selected Object");
    deleteObjectAction->setShortcut(QKeySequence::Delete);
    connect(deleteObjectAction, &QAction::triggered, this, [this]() { deleteSelectedObject(); });

    QMenu* view = menuBar()->addMenu("&View");
    m_panelsMenu = view->addMenu("Panels");
    m_panelsMenu->setObjectName("PanelsMenu");
    QAction* resetLayout = view->addAction("Reset Layout");
    resetLayout->setObjectName("ResetEditorLayoutAction");
    connect(resetLayout, &QAction::triggered, this, [this]() { resetWindowLayout(); });
    menuBar()->addMenu("&Project")->addAction("Project management — next milestone")->setEnabled(false);
    QMenu* run = menuBar()->addMenu("&Run");
    m_runSceneAction = run->addAction("Run Scene");
    m_runSceneAction->setShortcut(QKeySequence(Qt::Key_F5));
    connect(m_runSceneAction, &QAction::triggered, this, [this]() { runScene(); });
    m_stopRuntimeAction = run->addAction("Stop Runtime");
    m_stopRuntimeAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
    m_stopRuntimeAction->setEnabled(false);
    connect(m_stopRuntimeAction, &QAction::triggered, this, [this]() { stopRuntime(); });

    QMenu* build = menuBar()->addMenu("&Build");
    build->addAction("Build Project")->setEnabled(false);
    build->addAction("Export Project...")->setEnabled(false);
    menuBar()->addMenu("&Help")->addAction("About Veyra", this, [this]()
    {
        QMessageBox::about(this, "About Veyra Engine",
            "Veyra Engine 0.1.0\nAn independent cross-platform 2D/3D game engine.\n"
            "This milestone provides editable 2D scenes and scene-file persistence.");
    });
}

void EditorMainWindow::createToolbar()
{
    QToolBar* toolbar = addToolBar("Scene Tools");
    toolbar->setObjectName("SceneToolsToolbar");
    toolbar->setMovable(false);
    connect(toolbar->addAction("Add Object"), &QAction::triggered,
            this, [this]() { addSceneObject(); });
    connect(toolbar->addAction("Delete"), &QAction::triggered,
            this, [this]() { deleteSelectedObject(); });
    connect(toolbar->addAction("Import Sprite"), &QAction::triggered,
            this, [this]() { importSprite(); });
    toolbar->addSeparator();
    connect(toolbar->addAction("Save Scene"), &QAction::triggered,
            this, [this]() { (void)saveScene(); });
    toolbar->addSeparator();
    toolbar->addAction(m_runSceneAction);
    toolbar->addAction(m_stopRuntimeAction);
}

QDockWidget* EditorMainWindow::createInformationDock(
    const QString& title, const QString& objectName, const QString& description)
{
    auto* dock = new QDockWidget(title, this);
    dock->setObjectName(objectName);
    configureDockWidget(dock);
    auto* content = new QWidget(dock);
    auto* layout = new QVBoxLayout(content);
    auto* explanation = new QLabel(description, content);
    explanation->setWordWrap(true);
    explanation->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    layout->addWidget(explanation);
    layout->addStretch(1);
    dock->setWidget(content);
    installDockTitleBar(dock);
    return dock;
}

void EditorMainWindow::configureDockWidget(QDockWidget* dock)
{
    if (dock == nullptr)
        return;

    dock->setAllowedAreas(Qt::AllDockWidgetAreas);
    dock->setFeatures(QDockWidget::DockWidgetClosable |
                      QDockWidget::DockWidgetMovable |
                      QDockWidget::DockWidgetFloatable);
}

void EditorMainWindow::installDockTitleBar(QDockWidget* dock)
{
    if (dock == nullptr)
        return;

    auto* titleBar = new QWidget(dock);
    titleBar->setObjectName(dock->objectName() + QStringLiteral("TitleBar"));
    titleBar->setMinimumHeight(28);
    auto* titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(7, 2, 4, 2);
    titleLayout->setSpacing(3);

    auto* title = new QLabel(dock->windowTitle(), titleBar);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->setStyleSheet(QStringLiteral("font-weight: 600;"));
    titleLayout->addWidget(title, 1);

    const auto makeButton = [titleBar, titleLayout, dock](
        const QString& suffix, const QString& text, const QString& tooltip)
    {
        auto* button = new QToolButton(titleBar);
        button->setObjectName(dock->objectName() + suffix);
        button->setText(text);
        button->setToolTip(tooltip);
        button->setAccessibleName(tooltip);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setFixedSize(27, 23);
        titleLayout->addWidget(button);
        return button;
    };

    auto* placementButton = makeButton(
        QStringLiteral("DockLocationButton"), QStringLiteral("Dock ▾"),
        QStringLiteral("Choose panel docking location"));
    placementButton->setPopupMode(QToolButton::InstantPopup);
    auto* placementMenu = new QMenu(placementButton);
    placementMenu->setObjectName(dock->objectName() + QStringLiteral("DockLocationMenu"));

    const auto addDockAreaAction = [this, dock, placementMenu](
        const QString& label, const QString& suffix, Qt::DockWidgetArea area)
    {
        QAction* action = placementMenu->addAction(label);
        action->setObjectName(QStringLiteral("DockPanel_%1_%2")
            .arg(dock->objectName(), suffix));
        connect(action, &QAction::triggered, this, [this, dock, area]()
        {
            moveDockToArea(dock, area);
        });
    };
    addDockAreaAction(QStringLiteral("Dock Left"), QStringLiteral("Left"),
                      Qt::LeftDockWidgetArea);
    addDockAreaAction(QStringLiteral("Dock Right"), QStringLiteral("Right"),
                      Qt::RightDockWidgetArea);
    addDockAreaAction(QStringLiteral("Dock Top"), QStringLiteral("Top"),
                      Qt::TopDockWidgetArea);
    addDockAreaAction(QStringLiteral("Dock Bottom"), QStringLiteral("Bottom"),
                      Qt::BottomDockWidgetArea);
    placementMenu->addSeparator();
    QAction* floatAction = placementMenu->addAction(QStringLiteral("Float Panel"));
    floatAction->setObjectName(QStringLiteral("DockPanel_%1_Float")
        .arg(dock->objectName()));
    connect(floatAction, &QAction::triggered, this, [this, dock]()
    {
        if (m_maximizedDock == dock)
            restoreMaximizedDock();
        dock->setFloating(true);
        dock->show();
        dock->raise();
    });
    placementButton->setMenu(placementMenu);

    auto* collapseButton = makeButton(
        QStringLiteral("CollapseButton"), QStringLiteral("−"),
        QStringLiteral("Minimize panel content"));
    connect(collapseButton, &QToolButton::clicked, this, [dock, collapseButton]()
    {
        const bool collapsed = dock->property("veyraCollapsed").toBool();
        dock->setProperty("veyraCollapsed", !collapsed);
        if (dock->widget() != nullptr)
            dock->widget()->setVisible(collapsed);
        collapseButton->setText(collapsed ? QStringLiteral("−") : QStringLiteral("+"));
        collapseButton->setToolTip(collapsed
            ? QStringLiteral("Minimize panel content")
            : QStringLiteral("Restore panel content"));
        collapseButton->setAccessibleName(collapseButton->toolTip());
    });

    auto* maximizeButton = makeButton(
        QStringLiteral("MaximizeButton"), QStringLiteral("□"),
        QStringLiteral("Maximize panel"));
    connect(maximizeButton, &QToolButton::clicked, this, [this, dock]()
    {
        if (m_maximizedDock == dock)
            restoreMaximizedDock();
        else
            maximizeDock(dock);
    });

    auto* closeButton = makeButton(
        QStringLiteral("CloseButton"), QStringLiteral("×"),
        QStringLiteral("Close panel"));
    connect(closeButton, &QToolButton::clicked, this, [this, dock]()
    {
        if (m_maximizedDock == dock)
            restoreMaximizedDock();
        dock->close();
    });

    dock->setTitleBarWidget(titleBar);
}

void EditorMainWindow::moveDockToArea(QDockWidget* dock, Qt::DockWidgetArea area)
{
    if (dock == nullptr)
        return;
    if (m_maximizedDock == dock)
        restoreMaximizedDock();

    dock->setFloating(false);
    addDockWidget(area, dock);
    dock->show();
    dock->raise();
    if (dock == m_inspectorDock)
        updateInspectorLayout();
}

void EditorMainWindow::maximizeDock(QDockWidget* dock)
{
    if (dock == nullptr)
        return;
    if (m_maximizedDock != nullptr)
        restoreMaximizedDock();

    m_maximizedDock = dock;
    m_maximizedWasFloating = dock->isFloating();
    m_maximizedOriginalArea = m_maximizedWasFloating
        ? Qt::NoDockWidgetArea : dockWidgetArea(dock);
    m_maximizedOriginalGeometry = dock->geometry();

    dock->setFloating(true);
    dock->showMaximized();

    if (auto* button = dock->findChild<QToolButton*>(
            dock->objectName() + QStringLiteral("MaximizeButton")))
    {
        button->setText(QStringLiteral("↙"));
        button->setToolTip(QStringLiteral("Restore panel to its previous size and dock"));
        button->setAccessibleName(button->toolTip());
    }
}

void EditorMainWindow::restoreMaximizedDock()
{
    if (m_maximizedDock == nullptr)
        return;

    QDockWidget* dock = m_maximizedDock;
    m_maximizedDock = nullptr;
    dock->showNormal();

    if (m_maximizedWasFloating)
    {
        dock->setFloating(true);
        dock->setGeometry(m_maximizedOriginalGeometry);
    }
    else
    {
        dock->setFloating(false);
        addDockWidget(m_maximizedOriginalArea, dock);
    }
    dock->show();

    if (auto* button = dock->findChild<QToolButton*>(
            dock->objectName() + QStringLiteral("MaximizeButton")))
    {
        button->setText(QStringLiteral("□"));
        button->setToolTip(QStringLiteral("Maximize panel"));
        button->setAccessibleName(button->toolTip());
    }
    if (dock == m_inspectorDock)
        updateInspectorLayout();
}

void EditorMainWindow::updateInspectorLayout()
{
    if (m_inspectorDock == nullptr || m_inspectorForm == nullptr)
        return;

    const Qt::DockWidgetArea area = dockWidgetArea(m_inspectorDock);
    const bool horizontal = !m_inspectorDock->isFloating() &&
        (area == Qt::TopDockWidgetArea || area == Qt::BottomDockWidgetArea);

    m_inspectorForm->setDirection(horizontal
        ? QBoxLayout::LeftToRight
        : QBoxLayout::TopToBottom);

    for (QWidget* column : m_transformColumns)
    {
        if (column != nullptr)
            column->setMaximumWidth(horizontal ? QWIDGETSIZE_MAX : 260);
    }
}

void EditorMainWindow::createDockPanels()
{
    m_hierarchyDock = new QDockWidget("Scene Hierarchy", this);
    m_hierarchyDock->setObjectName("SceneHierarchyDock");
    configureDockWidget(m_hierarchyDock);
    m_hierarchy = new QTreeWidget(m_hierarchyDock);
    m_hierarchy->setHeaderLabels({"Scene Objects"});
    m_hierarchy->setRootIsDecorated(false);
    m_hierarchy->setSelectionMode(QAbstractItemView::SingleSelection);
    m_hierarchy->setEditTriggers(QAbstractItemView::EditKeyPressed |
                                 QAbstractItemView::SelectedClicked);
    m_hierarchyDock->setWidget(m_hierarchy);
    installDockTitleBar(m_hierarchyDock);
    addDockWidget(Qt::LeftDockWidgetArea, m_hierarchyDock);

    connect(m_hierarchy, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* current, QTreeWidgetItem*)
    {
        const QString id = current ? current->data(0, Qt::UserRole).toString() : QString();
        selectObject(id);
        m_sceneViewport->setSelectedObject(id);
    });
    connect(m_hierarchy, &QTreeWidget::itemChanged, this,
            [this](QTreeWidgetItem* item, int)
    {
        if (SceneObject* object = m_document->find(item->data(0, Qt::UserRole).toString()))
        {
            const QString name = item->text(0).trimmed();
            if (!name.isEmpty())
                object->name = name;
            else
                item->setText(0, object->name);

            m_document->markModified();
            m_sceneViewport->refresh();
            updateWindowTitle();
        }
    });

    m_inspectorDock = new QDockWidget("Inspector", this);
    m_inspectorDock->setObjectName("InspectorDock");
    auto* inspector = new QWidget(m_inspectorDock);
    inspector->setMinimumSize(190, 70);
    m_inspectorForm = new QBoxLayout(QBoxLayout::LeftToRight, inspector);
    m_inspectorForm->setObjectName("InspectorTransformLayout");
    m_inspectorForm->setContentsMargins(8, 5, 8, 5);
    m_inspectorForm->setSpacing(8);
    const std::array<QString, 7> labels = {
        "Position X", "Position Y", "Rotation", "Scale X", "Scale Y", "Width", "Height"
    };

    for (int i = 0; i < 7; ++i)
    {
        auto* field = new QDoubleSpinBox(inspector);
        field->setRange(i >= 3 ? 0.001 : -100000.0, 100000.0);
        field->setDecimals(3);
        field->setSingleStep(i == 2 ? 5.0 : (i >= 3 ? 0.1 : 1.0));
        field->setEnabled(false);
        m_transformFields[i] = field;
        auto* fieldColumn = new QWidget(inspector);
        auto* fieldLayout = new QVBoxLayout(fieldColumn);
        fieldLayout->setContentsMargins(0, 0, 0, 0);
        fieldLayout->setSpacing(3);
        auto* fieldLabel = new QLabel(labels[static_cast<size_t>(i)], fieldColumn);
        fieldLayout->addWidget(fieldLabel);
        fieldLayout->addWidget(field);
        m_transformColumns[static_cast<size_t>(i)] = fieldColumn;
        m_inspectorForm->addWidget(fieldColumn);

        connect(field, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
                [this, i](double value)
        {
            if (m_refreshingInspector) return;
            SceneObject* object = m_document->find(m_selectedId);
            if (!object) return;

            switch (i)
            {
                case 0: object->x = value; break;
                case 1: object->y = value; break;
                case 2: object->rotation = value; break;
                case 3: object->scaleX = value; break;
                case 4: object->scaleY = value; break;
                case 5: object->width = value; break;
                case 6: object->height = value; break;
            }

            m_document->markModified();
            m_sceneViewport->refresh();
            updateWindowTitle();
        });
    }

    auto* inspectorTip = new QLabel("Select an object • drag to move • drag handles to resize", inspector);
    inspectorTip->setWordWrap(true);
    m_colorButton = new QPushButton("Fill: #5D6F89", inspector);
    m_colorButton->setObjectName("ObjectFillColorButton");
    m_colorButton->setEnabled(false);
    m_inspectorForm->addWidget(m_colorButton);
    connect(m_colorButton, &QPushButton::clicked, this, [this]()
    {
        SceneObject* object = m_document->find(m_selectedId);
        if (object == nullptr) return;
        const QColor selected = QColorDialog::getColor(QColor(object->fillColor),
            this, "Choose Object Fill Color");
        if (!selected.isValid()) return;
        object->fillColor = selected.name(QColor::HexRgb).toUpper();
        m_document->markModified();
        refreshInspector();
        m_sceneViewport->refresh();
        updateWindowTitle();
    });
    m_inspectorForm->addWidget(inspectorTip, 1);
    m_inspectorDock->setWidget(inspector);
    configureDockWidget(m_inspectorDock);
    installDockTitleBar(m_inspectorDock);
    connect(m_inspectorDock, &QDockWidget::dockLocationChanged, this,
            [this](Qt::DockWidgetArea) { updateInspectorLayout(); });
    connect(m_inspectorDock, &QDockWidget::topLevelChanged, this,
            [this](bool) { updateInspectorLayout(); });
    addDockWidget(Qt::TopDockWidgetArea, m_inspectorDock);

    m_assetBrowserDock = createInformationDock("Asset Browser", "AssetBrowserDock",
        "Project asset browser. Imported scene images are listed in Recent Uploads.");
    m_outputDock = new QDockWidget("Output", this);
    m_outputDock->setObjectName("OutputDock");
    configureDockWidget(m_outputDock);
    m_outputLog = new QPlainTextEdit(m_outputDock);
    m_outputLog->setReadOnly(true);
    m_outputLog->setMaximumBlockCount(2000);
    m_outputLog->setPlaceholderText("Runtime and build output will appear here.");
    m_outputDock->setWidget(m_outputLog);
    installDockTitleBar(m_outputDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_assetBrowserDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_outputDock);
    tabifyDockWidget(m_assetBrowserDock, m_outputDock);

    m_recentUploadsDock = new QDockWidget("Recent Uploads", this);
    m_recentUploadsDock->setObjectName("RecentUploadsDock");
    auto* recentContent = new QWidget(m_recentUploadsDock);
    auto* recentLayout = new QVBoxLayout(recentContent);
    m_recentUploadsList = new QListWidget(recentContent);
    m_recentUploadsList->setObjectName("RecentUploadsList");
    m_recentUploadsList->setIconSize(QSize(48, 48));
    m_recentUploadsList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recentUploadsList->setAlternatingRowColors(true);
    m_recentUploadsList->setWordWrap(true);
    m_recentUploadsList->setToolTip("Images found in the current scene's Assets folder.");
    recentLayout->addWidget(m_recentUploadsList, 1);
    m_removeRecentUploadButton = new QPushButton("Remove Unused Asset…", recentContent);
    m_removeRecentUploadButton->setObjectName("RemoveRecentUploadButton");
    recentLayout->addWidget(m_removeRecentUploadButton);
    m_recentUploadsDock->setWidget(recentContent);
    configureDockWidget(m_recentUploadsDock);
    installDockTitleBar(m_recentUploadsDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_recentUploadsDock);
    tabifyDockWidget(m_assetBrowserDock, m_recentUploadsDock);
    connect(m_removeRecentUploadButton, &QPushButton::clicked,
            this, [this]() { removeSelectedRecentUpload(); });

    const std::array<QDockWidget*, 5> docks = {
        m_inspectorDock, m_hierarchyDock, m_assetBrowserDock, m_outputDock, m_recentUploadsDock
    };
    const std::array<QString, 5> dockLabels = {
        QStringLiteral("Inspector"), QStringLiteral("Scene Hierarchy"),
        QStringLiteral("Asset Browser"), QStringLiteral("Output"),
        QStringLiteral("Recent Uploads")
    };
    for (size_t i = 0; i < docks.size(); ++i)
    {
        QAction* toggle = docks[i]->toggleViewAction();
        toggle->setText(dockLabels[i]);
        toggle->setObjectName(QStringLiteral("TogglePanel_%1").arg(docks[i]->objectName()));
        m_panelsMenu->addAction(toggle);
    }
    restoreWindowLayout();
    updateInspectorLayout();
    updateRuntimeActions();
}

void EditorMainWindow::refreshHierarchy()
{
    m_hierarchy->blockSignals(true);
    m_hierarchy->clear();
    for (const auto& object : m_document->objects())
    {
        auto* item = new QTreeWidgetItem(m_hierarchy, {object.name});
        item->setData(0, Qt::UserRole, object.id);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        if (object.id == m_selectedId) m_hierarchy->setCurrentItem(item);
    }
    m_hierarchy->blockSignals(false);
    m_sceneViewport->refresh();
}

void EditorMainWindow::selectObject(const QString& id)
{
    m_selectedId = id;
    refreshInspector();
}

void EditorMainWindow::refreshInspector()
{
    const SceneObject* object = m_document->find(m_selectedId);
    m_refreshingInspector = true;

    const std::array<double, 7> values = object
        ? std::array<double, 7>{object->x, object->y, object->rotation, object->scaleX,
                                object->scaleY, object->width, object->height}
        : std::array<double, 7>{0, 0, 0, 1, 1, 100, 100};

    for (int i = 0; i < 7; ++i)
    {
        m_transformFields[i]->setEnabled(object != nullptr);
        m_transformFields[i]->setValue(values[static_cast<size_t>(i)]);
    }
    if (m_colorButton != nullptr)
    {
        m_colorButton->setEnabled(object != nullptr);
        const QString color = object ? object->fillColor : QStringLiteral("#5D6F89");
        m_colorButton->setText(QStringLiteral("Fill: %1").arg(color));
        const QString textColor = QColor(color).lightness() < 128
            ? QStringLiteral("white") : QStringLiteral("black");
        m_colorButton->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; }")
            .arg(color, textColor));
    }
    m_refreshingInspector = false;
}

void EditorMainWindow::updateWindowTitle()
{
    const QString path = m_document->filePath().isEmpty()
        ? QStringLiteral("Untitled Scene") : m_document->filePath();
    setWindowTitle(QStringLiteral("%1%2 — Veyra Engine Editor 0.1.0")
        .arg(m_document->isModified() ? "*" : "").arg(path));
}

bool EditorMainWindow::confirmDiscardChanges()
{
    if (!m_document || !m_document->isModified())
        return true;

    QMessageBox prompt(QMessageBox::Warning, "Unsaved Scene Changes",
        "This scene has unsaved changes. Save them before continuing?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    prompt.setDefaultButton(QMessageBox::Save);

    const int choice = prompt.exec();
    if (choice == QMessageBox::Save)
        return saveScene();
    return choice == QMessageBox::Discard;
}

void EditorMainWindow::newScene()
{
    if (!confirmDiscardChanges())
        return;

    m_document = std::make_unique<SceneDocument>();
    m_sceneViewport->setDocument(m_document.get());
    m_selectedId.clear();
    m_sceneViewport->setSelectedObject(QString());
    refreshHierarchy();
    refreshInspector();
    refreshRecentUploads();
    updateWindowTitle();
    statusBar()->showMessage("New scene created.", 3000);
}

void EditorMainWindow::openScene()
{
    const QString path = QFileDialog::getOpenFileName(this, "Open Veyra Scene", {},
        "Veyra Scene (*.vscene);;JSON files (*.json)");
    if (path.isEmpty() || !confirmDiscardChanges())
        return;

    QString error;
    if (!m_document->load(path, &error))
    {
        QMessageBox::critical(this, "Could not open scene", error);
        return;
    }

    m_selectedId.clear();
    m_sceneViewport->setSelectedObject(QString());
    refreshHierarchy();
    refreshInspector();
    refreshRecentUploads();
    updateWindowTitle();
    statusBar()->showMessage("Scene loaded.", 3000);
}

bool EditorMainWindow::saveScene()
{
    if (m_document->filePath().isEmpty())
        return saveSceneAs();

    QString error;
    if (!m_document->save(m_document->filePath(), &error))
    {
        QMessageBox::critical(this, "Could not save scene", error);
        return false;
    }

    updateWindowTitle();
    statusBar()->showMessage("Scene saved.", 3000);
    return true;
}

bool EditorMainWindow::saveSceneAs()
{
    const QString path = QFileDialog::getSaveFileName(this, "Save Veyra Scene", "Scene.vscene",
        "Veyra Scene (*.vscene)");
    if (path.isEmpty())
        return false;

    QString error;
    if (!m_document->save(path, &error))
    {
        QMessageBox::critical(this, "Could not save scene", error);
        return false;
    }

    updateWindowTitle();
    statusBar()->showMessage("Scene saved.", 3000);
    return true;
}

void EditorMainWindow::addSceneObject()
{
    bool shapeAccepted = false;
    const QStringList shapes = { "Rectangle", "Circle", "Triangle" };
    const QString selectedShape = QInputDialog::getItem(this, "Choose Object Shape",
        "Shape:", shapes, 0, false, &shapeAccepted);
    if (!shapeAccepted)
        return;

    bool nameAccepted = false;
    const QString name = QInputDialog::getText(this, "Name Scene Object",
        "Object name:", QLineEdit::Normal, selectedShape, &nameAccepted);
    if (!nameAccepted)
        return;

    SceneObject& object = m_document->addObject(name);
    object.shape = selectedShape.toLower();
    m_selectedId = object.id;
    refreshHierarchy();
    selectObject(m_selectedId);
    m_sceneViewport->setSelectedObject(m_selectedId);
    updateWindowTitle();
}

void EditorMainWindow::importSprite()
{
    if (m_document->filePath().isEmpty() && !saveSceneAs())
        return;

    const QString sourcePath = QFileDialog::getOpenFileName(this, "Import Sprite Image", {},
        "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    if (sourcePath.isEmpty())
        return;

    QImageReader reader(sourcePath);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull())
    {
        QMessageBox::warning(this, "Could not import sprite",
            "The selected file is not a supported or readable image.");
        return;
    }

    const QFileInfo sceneInfo(m_document->filePath());
    QDir sceneDirectory(sceneInfo.absolutePath());
    if (!sceneDirectory.mkpath(QStringLiteral("Assets")))
    {
        QMessageBox::critical(this, "Could not import sprite",
            "Veyra could not create the scene's Assets folder.");
        return;
    }

    const QFileInfo sourceInfo(sourcePath);
    const QString relativePath = QStringLiteral("Assets/") + sourceInfo.fileName();
    const QString destinationPath = sceneDirectory.filePath(relativePath);
    if (QFileInfo::exists(destinationPath) && QFileInfo(sourcePath).absoluteFilePath() !=
        QFileInfo(destinationPath).absoluteFilePath())
    {
        QMessageBox::warning(this, "Sprite already exists",
            "An asset with this filename already exists in the scene's Assets folder. Rename the source image and import it again.");
        return;
    }
    if (QFileInfo(sourcePath).absoluteFilePath() != QFileInfo(destinationPath).absoluteFilePath() &&
        !QFile::copy(sourcePath, destinationPath))
    {
        QMessageBox::critical(this, "Could not import sprite",
            "Veyra could not copy the image into the scene's Assets folder.");
        return;
    }

    SceneObject& object = m_document->addObject(sourceInfo.completeBaseName());
    object.shape = QStringLiteral("sprite");
    object.assetPath = relativePath;
    object.width = static_cast<double>(image.width());
    object.height = static_cast<double>(image.height());
    m_selectedId = object.id;
    refreshHierarchy();
    selectObject(m_selectedId);
    m_sceneViewport->setSelectedObject(m_selectedId);
    updateWindowTitle();
    refreshRecentUploads();
    statusBar()->showMessage("Sprite imported and added to the scene.", 5000);
}

void EditorMainWindow::deleteSelectedObject()
{
    if (m_selectedId.isEmpty())
        return;

    const SceneObject* selected = m_document->find(m_selectedId);
    if (selected == nullptr) return;
    const QString assetPath = selected->shape == QStringLiteral("sprite")
        ? selected->assetPath : QString();
    const QString objectId = selected->id;
    const int remainingReferences = assetPath.isEmpty()
        ? 0 : assetReferenceCount(assetPath, objectId);

    bool deleteAsset = false;
    if (!assetPath.isEmpty() && remainingReferences > 0)
    {
        QMessageBox::information(this, "Sprite asset is shared",
            QString("The image %1 is still used by %2 other scene object(s). "
                    "The object will be removed, but the shared image will be kept.")
                .arg(QFileInfo(assetPath).fileName()).arg(remainingReferences));
    }
    else if (!assetPath.isEmpty())
    {
        QMessageBox prompt(QMessageBox::Question, "Delete sprite asset too?",
            QString("Remove the sprite object and delete its copied image from this scene's Assets folder?\n\n%1")
                .arg(assetPath),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, this);
        prompt.setDefaultButton(QMessageBox::No);
        const int choice = prompt.exec();
        if (choice == QMessageBox::Cancel) return;
        deleteAsset = choice == QMessageBox::Yes;
    }

    if (deleteAsset)
    {
        QString absolutePath;
        if (!resolveSceneAssetPath(assetPath, &absolutePath) || !QFile::remove(absolutePath))
        {
            QMessageBox::warning(this, "Asset was not deleted",
                "The image could not be safely resolved inside the current scene's Assets folder. "
                "The scene object will still be removed and the file will be kept.");
        }
    }

    m_document->removeObject(objectId);
    m_selectedId.clear();
    m_sceneViewport->setSelectedObject(QString());
    refreshHierarchy();
    refreshInspector();
    refreshRecentUploads();
    updateWindowTitle();
}

QString EditorMainWindow::sceneAssetsDirectory() const
{
    if (m_document == nullptr || m_document->filePath().isEmpty())
        return {};
    return QFileInfo(m_document->filePath()).dir().filePath(QStringLiteral("Assets"));
}

bool EditorMainWindow::resolveSceneAssetPath(const QString& relativePath, QString* absolutePath) const
{
    if (relativePath.isEmpty() || relativePath.contains(QChar(92)) ||
        relativePath.contains(QLatin1Char(':')) ||
        relativePath.startsWith(QLatin1Char('/')) ||
        relativePath.split(QLatin1Char('/')).contains(QStringLiteral("..")))
        return false;

    const QString normalized = QDir::cleanPath(relativePath);
    if (!normalized.startsWith(QStringLiteral("Assets/"), Qt::CaseInsensitive))
        return false;

    const QString assetsRoot = QFileInfo(sceneAssetsDirectory()).canonicalFilePath();
    const QString candidate = QFileInfo(QFileInfo(m_document->filePath()).dir().filePath(normalized))
                                  .canonicalFilePath();
    if (assetsRoot.isEmpty() || candidate.isEmpty()) return false;

    QString rootPrefix = QDir::cleanPath(assetsRoot);
    if (!rootPrefix.endsWith(QDir::separator())) rootPrefix += QDir::separator();
#if defined(Q_OS_WIN)
    const bool inside = candidate.startsWith(rootPrefix, Qt::CaseInsensitive);
#else
    const bool inside = candidate.startsWith(rootPrefix, Qt::CaseSensitive);
#endif
    if (!inside) return false;
    if (absolutePath != nullptr) *absolutePath = candidate;
    return QFileInfo(candidate).isFile();
}

int EditorMainWindow::assetReferenceCount(const QString& relativePath, const QString& excludingObjectId) const
{
    if (m_document == nullptr || relativePath.isEmpty()) return 0;
    int count = 0;
    for (const SceneObject& object : m_document->objects())
    {
        if (object.id != excludingObjectId &&
            object.shape == QStringLiteral("sprite") &&
            QDir::cleanPath(object.assetPath) == QDir::cleanPath(relativePath))
            ++count;
    }
    return count;
}

void EditorMainWindow::refreshRecentUploads()
{
    if (m_recentUploadsList == nullptr) return;
    m_recentUploadsList->clear();

    const QString assetsPath = sceneAssetsDirectory();
    if (assetsPath.isEmpty() || !QDir(assetsPath).exists())
    {
        auto* empty = new QListWidgetItem("Save a scene and import an image to see it here.");
        empty->setFlags(Qt::NoItemFlags);
        m_recentUploadsList->addItem(empty);
        m_removeRecentUploadButton->setEnabled(false);
        return;
    }

    const QStringList filters = {
        QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
        QStringLiteral("*.bmp"), QStringLiteral("*.gif"), QStringLiteral("*.webp")
    };
    const QFileInfoList files = QDir(assetsPath).entryInfoList(filters, QDir::Files, QDir::Name);
    for (const QFileInfo& info : files)
    {
        QImageReader reader(info.absoluteFilePath());
        reader.setAutoTransform(true);
        const QSize sourceSize = reader.size();
        reader.setScaledSize(QSize(96, 96));
        const QImage thumbnail = reader.read();
        const QString relative = QStringLiteral("Assets/") + info.fileName();
        auto* item = new QListWidgetItem(
            QIcon(QPixmap::fromImage(thumbnail)),
            QStringLiteral("%1\n%2 • %3 × %4")
                .arg(info.fileName(), info.suffix().toUpper())
                .arg(sourceSize.width())
                .arg(sourceSize.height()));
        item->setData(Qt::UserRole, relative);
        item->setToolTip(relative);
        m_recentUploadsList->addItem(item);
    }

    if (files.isEmpty())
    {
        auto* empty = new QListWidgetItem("No imported images in this scene.");
        empty->setFlags(Qt::NoItemFlags);
        m_recentUploadsList->addItem(empty);
    }
    m_removeRecentUploadButton->setEnabled(!files.isEmpty());
}

void EditorMainWindow::removeSelectedRecentUpload()
{
    if (m_recentUploadsList == nullptr || m_document == nullptr) return;
    const QListWidgetItem* current = m_recentUploadsList->currentItem();
    if (current == nullptr) return;
    const QString relativePath = current->data(Qt::UserRole).toString();
    if (relativePath.isEmpty()) return;

    if (assetReferenceCount(relativePath) > 0)
    {
        QMessageBox::warning(this, "Asset is still in use",
            "This image is referenced by one or more sprite objects in the current scene. "
            "Delete those sprite objects first; the asset has been kept.");
        return;
    }

    QString absolutePath;
    if (!resolveSceneAssetPath(relativePath, &absolutePath))
    {
        QMessageBox::warning(this, "Unsafe asset path",
            "Veyra refused to remove this file because it is not a regular file inside the current scene's Assets folder.");
        return;
    }

    const auto choice = QMessageBox::question(this, "Remove unused asset?",
        QString("Permanently remove this unused image from the current scene?\n\n%1").arg(relativePath),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (choice != QMessageBox::Yes) return;
    if (!QFile::remove(absolutePath))
    {
        QMessageBox::warning(this, "Could not remove asset",
            "The image could not be deleted. Check file permissions and try again.");
        return;
    }
    refreshRecentUploads();
    statusBar()->showMessage("Unused scene asset removed.", 4000);
}

void EditorMainWindow::restoreWindowLayout()
{
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("editor/windowGeometry")).toByteArray();
    const QByteArray state = settings.value(QStringLiteral("editor/windowState")).toByteArray();
    const bool geometryRestored = geometry.isEmpty() || restoreGeometry(geometry);
    const bool stateRestored = state.isEmpty() || restoreState(state, 2);

    if (!geometryRestored)
        resize(1440, 900);

    if (!stateRestored || (geometry.isEmpty() && state.isEmpty()))
        resetWindowLayout();

    updateInspectorLayout();
}

void EditorMainWindow::resetWindowLayout()
{
    restoreMaximizedDock();
    QSettings settings;
    settings.remove(QStringLiteral("editor/windowGeometry"));
    settings.remove(QStringLiteral("editor/windowState"));
    resize(1440, 900);
    if (m_hierarchyDock != nullptr) {
        m_hierarchyDock->setFloating(false);
        addDockWidget(Qt::LeftDockWidgetArea, m_hierarchyDock);
        m_hierarchyDock->show();
    }
    if (m_inspectorDock != nullptr) {
        m_inspectorDock->setFloating(false);
        addDockWidget(Qt::TopDockWidgetArea, m_inspectorDock);
        m_inspectorDock->show();
    }
    if (m_assetBrowserDock != nullptr) {
        m_assetBrowserDock->setFloating(false);
        addDockWidget(Qt::BottomDockWidgetArea, m_assetBrowserDock);
        m_assetBrowserDock->show();
    }
    if (m_outputDock != nullptr) {
        m_outputDock->setFloating(false);
        addDockWidget(Qt::BottomDockWidgetArea, m_outputDock);
        m_outputDock->show();
    }
    if (m_recentUploadsDock != nullptr) {
        m_recentUploadsDock->setFloating(false);
        addDockWidget(Qt::BottomDockWidgetArea, m_recentUploadsDock);
        m_recentUploadsDock->show();
    }
    if (m_assetBrowserDock && m_outputDock) tabifyDockWidget(m_assetBrowserDock, m_outputDock);
    if (m_assetBrowserDock && m_recentUploadsDock) tabifyDockWidget(m_assetBrowserDock, m_recentUploadsDock);
    if (m_outputDock) m_outputDock->raise();
    updateInspectorLayout();
}

QString EditorMainWindow::resolveRuntimeExecutable() const
{
#ifdef Q_OS_WIN
    const QString executableName = QStringLiteral("VeyraRuntime.exe");
#else
    const QString executableName = QStringLiteral("VeyraRuntime");
#endif

    const QString configured = qEnvironmentVariable("VEYRA_RUNTIME_PATH").trimmed();
    if (!configured.isEmpty() && QFileInfo::exists(configured) &&
        QFileInfo(configured).isFile())
        return QFileInfo(configured).absoluteFilePath();

    const QDir applicationDirectory(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        applicationDirectory.filePath(QStringLiteral("../runtime/") + executableName),
        applicationDirectory.filePath(executableName),
        QDir::current().filePath(QStringLiteral("runtime/") + executableName)
    };
    for (const QString& candidate : candidates)
    {
        const QFileInfo info(candidate);
        if (info.exists() && info.isFile())
            return info.absoluteFilePath();
    }
    return {};
}

void EditorMainWindow::appendRuntimeOutput(const QString& text)
{
    if (m_outputLog == nullptr || text.isEmpty())
        return;
    const QString normalized = text.trimmed();
    if (!normalized.isEmpty())
        m_outputLog->appendPlainText(normalized);
}

void EditorMainWindow::updateRuntimeActions()
{
    const bool running = m_runtimeProcess != nullptr &&
                         m_runtimeProcess->state() != QProcess::NotRunning;
    if (m_runSceneAction != nullptr)
        m_runSceneAction->setEnabled(!running);
    if (m_stopRuntimeAction != nullptr)
        m_stopRuntimeAction->setEnabled(running);
}

void EditorMainWindow::runScene()
{
    if (m_runtimeProcess != nullptr &&
        m_runtimeProcess->state() != QProcess::NotRunning)
    {
        statusBar()->showMessage("The Veyra Runtime is already running.", 4000);
        return;
    }

    if (m_document->filePath().isEmpty() || m_document->isModified())
    {
        if (!saveScene())
            return;
    }

    const QFileInfo sceneInfo(m_document->filePath());
    if (!sceneInfo.exists() || !sceneInfo.isFile())
    {
        QMessageBox::critical(this, "Cannot run scene",
            "Save the current scene to a valid .vscene file before running it.");
        return;
    }

    const QString runtimePath = resolveRuntimeExecutable();
    if (runtimePath.isEmpty())
    {
        QMessageBox::critical(this, "Veyra Runtime not found",
            "Veyra could not locate VeyraRuntime next to the editor. "
            "Install both components together or set VEYRA_RUNTIME_PATH to the runtime executable.");
        return;
    }

    auto* process = new QProcess(this);
    process->setProgram(runtimePath);
    process->setArguments({sceneInfo.absoluteFilePath()});
    process->setWorkingDirectory(sceneInfo.absolutePath());
    process->setProcessChannelMode(QProcess::SeparateChannels);
    m_runtimeProcess = process;
    updateRuntimeActions();

    connect(process, &QProcess::started, this, [this]()
    {
        appendRuntimeOutput("[Veyra Runtime process started]");
        statusBar()->showMessage("Veyra Runtime is running.", 4000);
    });
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process]()
    {
        appendRuntimeOutput(QString::fromLocal8Bit(process->readAllStandardOutput()));
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process]()
    {
        appendRuntimeOutput(QString::fromLocal8Bit(process->readAllStandardError()));
    });
    connect(process, &QProcess::finished, this,
            [this, process](int exitCode, QProcess::ExitStatus exitStatus)
    {
        appendRuntimeOutput(QString("[Veyra Runtime exited: code %1, %2]")
            .arg(exitCode)
            .arg(exitStatus == QProcess::NormalExit ? QStringLiteral("normal") : QStringLiteral("crashed")));
        if (m_runtimeProcess == process)
        {
            m_runtimeProcess = nullptr;
            process->deleteLater();
        }
        updateRuntimeActions();
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
        {
            appendRuntimeOutput(QStringLiteral("[Veyra Runtime failed to start: ") + process->errorString() + "]");
            if (m_runtimeProcess == process)
            {
                m_runtimeProcess = nullptr;
                process->deleteLater();
            }
            updateRuntimeActions();
            QMessageBox::critical(this, "Could not start Veyra Runtime", process->errorString());
        }
    });

    appendRuntimeOutput(QStringLiteral("[Launching] ") + runtimePath + " " + sceneInfo.absoluteFilePath());
    process->start();
}

void EditorMainWindow::stopRuntime()
{
    if (m_runtimeProcess == nullptr)
    {
        updateRuntimeActions();
        return;
    }

    QProcess* process = m_runtimeProcess;
    if (process->state() != QProcess::NotRunning)
    {
        process->terminate();
        if (!process->waitForFinished(2000))
        {
            process->kill();
            (void)process->waitForFinished(2000);
        }
    }

    if (m_runtimeProcess == process)
    {
        m_runtimeProcess = nullptr;
        appendRuntimeOutput("[Veyra Runtime stopped by the editor]");
        process->deleteLater();
    }
    updateRuntimeActions();
    statusBar()->showMessage("Veyra Runtime stopped.", 3000);
}

} // namespace Veyra
