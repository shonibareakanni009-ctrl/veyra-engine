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
#include <QBoxLayout>
#include <QColorDialog>
#include <QColor>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QIcon>
#include <QPixmap>
#include <QSize>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QListWidget>
#include <QListWidgetItem>
#include <QListView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QMessageBox>
#include <QStatusBar>
#include <QStringList>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QWidget>
#include <array>
#include <utility>

namespace Veyra
{
EditorMainWindow::EditorMainWindow(QWidget* parent)
    : QMainWindow(parent), m_document(std::make_unique<SceneDocument>())
{
    setObjectName("VeyraEditorMainWindow");
    resize(1440, 900);
    setMinimumSize(1000, 650);
    m_sceneViewport = new SceneViewport(m_document.get(), this);
    setCentralWidget(m_sceneViewport);
    createMenus();
    createToolbar();
    createDockPanels();
    QSettings settings(QStringLiteral("Veyra"), QStringLiteral("VeyraEngineEditor"));
    const QByteArray savedGeometry = settings.value(QStringLiteral("MainWindow/Geometry")).toByteArray();
    const QByteArray savedDockState = settings.value(QStringLiteral("MainWindow/DockState")).toByteArray();
    if (!savedGeometry.isEmpty()) restoreGeometry(savedGeometry);
    if (!savedDockState.isEmpty()) restoreState(savedDockState, 1);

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
    QSettings settings(QStringLiteral("Veyra"), QStringLiteral("VeyraEngineEditor"));
    settings.setValue(QStringLiteral("MainWindow/Geometry"), saveGeometry());
    settings.setValue(QStringLiteral("MainWindow/DockState"), saveState(1));
    stopRuntime();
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
    QAction* resetLayoutAction = view->addAction("Reset Layout");
    connect(resetLayoutAction, &QAction::triggered, this, [this]()
    {
        addDockWidget(Qt::LeftDockWidgetArea, m_hierarchyDock);
        addDockWidget(Qt::TopDockWidgetArea, m_inspectorDock);
        addDockWidget(Qt::BottomDockWidgetArea, m_assetBrowserDock);
        tabifyDockWidget(m_assetBrowserDock, m_recentUploadsDock);
        tabifyDockWidget(m_assetBrowserDock, m_outputDock);
        m_hierarchyDock->show();
        m_inspectorDock->show();
        m_assetBrowserDock->show();
        m_recentUploadsDock->show();
        m_outputDock->show();
        m_recentUploadsDock->raise();
    });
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
    dock->setAllowedAreas(Qt::AllDockWidgetAreas);
    auto* content = new QWidget(dock);
    auto* layout = new QVBoxLayout(content);
    auto* explanation = new QLabel(description, content);
    explanation->setWordWrap(true);
    explanation->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    layout->addWidget(explanation);
    layout->addStretch(1);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable | QDockWidget::DockWidgetClosable);
    dock->setWidget(content);
    return dock;
}

void EditorMainWindow::createDockPanels()
{
    m_hierarchyDock = new QDockWidget("Scene Hierarchy", this);
    m_hierarchyDock->setObjectName("SceneHierarchyDock");
    m_hierarchyDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    m_hierarchy = new QTreeWidget(m_hierarchyDock);
    m_hierarchy->setHeaderLabels({"Scene Objects"});
    m_hierarchy->setRootIsDecorated(false);
    m_hierarchy->setSelectionMode(QAbstractItemView::SingleSelection);
    m_hierarchy->setEditTriggers(QAbstractItemView::EditKeyPressed |
                                 QAbstractItemView::SelectedClicked);
    m_hierarchyDock->setWidget(m_hierarchy);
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
    m_inspectorDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    m_inspectorDock->setFeatures(QDockWidget::DockWidgetMovable |
                                 QDockWidget::DockWidgetFloatable |
                                 QDockWidget::DockWidgetClosable);
    auto* inspector = new QWidget(m_inspectorDock);
    auto* form = new QBoxLayout(QBoxLayout::LeftToRight, inspector);
    form->setContentsMargins(8, 4, 8, 4);
    form->setSpacing(8);
    const std::array<QString, 7> labels = {
        "Position X", "Position Y", "Rotation", "Scale X", "Scale Y", "Width", "Height"
    };
    std::array<QBoxLayout*, 7> fieldLayouts{};

    for (int i = 0; i < 7; ++i)
    {
        auto* field = new QDoubleSpinBox(inspector);
        field->setRange(i >= 3 ? 0.001 : -100000.0, 100000.0);
        field->setDecimals(3);
        field->setSingleStep(i == 2 ? 5.0 : (i >= 3 ? 0.1 : 1.0));
        field->setMinimumWidth(92);
        field->setMaximumWidth(120);
        field->setEnabled(false);
        m_transformFields[i] = field;
        auto* fieldColumn = new QWidget(inspector);
        fieldColumn->setMinimumWidth(100);
        auto* fieldLayout = new QBoxLayout(QBoxLayout::TopToBottom, fieldColumn);
        fieldLayout->setContentsMargins(0, 0, 0, 0);
        fieldLayout->setSpacing(2);
        fieldLayouts[static_cast<size_t>(i)] = fieldLayout;
        auto* fieldLabel = new QLabel(labels[static_cast<size_t>(i)], fieldColumn);
        fieldLayout->addWidget(fieldLabel);
        fieldLayout->addWidget(field);
        form->addWidget(fieldColumn);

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

    auto* colorColumn = new QWidget(inspector);
    auto* colorLayout = new QBoxLayout(QBoxLayout::TopToBottom, colorColumn);
    colorLayout->setContentsMargins(0, 0, 0, 0);
    colorLayout->setSpacing(2);
    colorLayout->addWidget(new QLabel("Fill Color", colorColumn));
    m_colorButton = new QPushButton("Default", colorColumn);
    m_colorButton->setMinimumWidth(100);
    colorLayout->addWidget(m_colorButton);
    form->addWidget(colorColumn);
    connect(m_colorButton, &QPushButton::clicked, this, [this]()
    {
        SceneObject* object = m_document->find(m_selectedId);
        if (!object || object->shape == QStringLiteral("sprite"))
            return;
        const QColor current(object->fillColor);
        const QColor selected = QColorDialog::getColor(
            current.isValid() ? current : QColor(QStringLiteral("#ffffff")),
            this, QStringLiteral("Choose Object Fill Color"));
        if (!selected.isValid())
            return;
        object->fillColor = selected.name(QColor::HexRgb);
        m_document->markModified();
        m_sceneViewport->refresh();
        updateColorButton();
        updateWindowTitle();
    });

    m_inspectorDock->setWidget(inspector);
    m_inspectorDock->setMinimumHeight(0);
    m_inspectorDock->setMaximumHeight(112);
    m_inspectorDock->setMaximumWidth(1100);
    addDockWidget(Qt::TopDockWidgetArea, m_inspectorDock);
    connect(m_inspectorDock, &QDockWidget::dockLocationChanged, this,
            [this, form, fieldLayouts, colorLayout](Qt::DockWidgetArea area)
    {
        const bool vertical = area == Qt::LeftDockWidgetArea ||
                              area == Qt::RightDockWidgetArea;
        form->setDirection(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        for (QBoxLayout* fieldLayout : fieldLayouts)
            if (fieldLayout)
                fieldLayout->setDirection(vertical ? QBoxLayout::LeftToRight
                                                   : QBoxLayout::TopToBottom);
        colorLayout->setDirection(vertical ? QBoxLayout::LeftToRight
                                           : QBoxLayout::TopToBottom);
        m_inspectorDock->setMaximumWidth(vertical ? QWIDGETSIZE_MAX : 1100);
        m_inspectorDock->setMaximumHeight(vertical ? QWIDGETSIZE_MAX : 112);
    });

    m_assetBrowserDock = createInformationDock("Asset Browser", "AssetBrowserDock",
        "Scene asset folder information and project asset browsing.");
    addDockWidget(Qt::BottomDockWidgetArea, m_assetBrowserDock);

    m_recentUploadsDock = new QDockWidget("Recent Uploads", this);
    m_recentUploadsDock->setObjectName("RecentUploadsDock");
    m_recentUploadsDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    m_recentUploadsDock->setFeatures(QDockWidget::DockWidgetMovable |
                                     QDockWidget::DockWidgetFloatable |
                                     QDockWidget::DockWidgetClosable);
    m_recentUploadsList = new QListWidget(m_recentUploadsDock);
    m_recentUploadsList->setIconSize(QSize(48, 48));
    m_recentUploadsList->setSpacing(5);
    m_recentUploadsList->setWordWrap(true);
    m_recentUploadsList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_recentUploadsDock->setWidget(m_recentUploadsList);
    addDockWidget(Qt::BottomDockWidgetArea, m_recentUploadsDock);
    tabifyDockWidget(m_assetBrowserDock, m_recentUploadsDock);

    connect(m_recentUploadsList, &QListWidget::customContextMenuRequested, this,
            [this](const QPoint& position)
    {
        QListWidgetItem* item = m_recentUploadsList->itemAt(position);
        if (!item) return;
        QMenu menu(this);
        QAction* removeAction = menu.addAction("Remove unused asset...");
        if (menu.exec(m_recentUploadsList->viewport()->mapToGlobal(position)) == removeAction)
            removeRecentUpload(item->data(Qt::UserRole).toString());
    });
    connect(m_recentUploadsList, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem* item)
    {
        const QString assetPath = item->data(Qt::UserRole).toString();
        for (const SceneObject& object : m_document->objects())
        {
            if (object.shape == QStringLiteral("sprite") && object.assetPath == assetPath)
            {
                m_selectedId = object.id;
                refreshHierarchy();
                selectObject(m_selectedId);
                m_sceneViewport->setSelectedObject(m_selectedId);
                break;
            }
        }
    });

    m_outputDock = new QDockWidget("Output", this);
    m_outputDock->setObjectName("OutputDock");
    m_outputDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    m_outputDock->setFeatures(QDockWidget::DockWidgetMovable |
                              QDockWidget::DockWidgetFloatable |
                              QDockWidget::DockWidgetClosable);
    m_outputLog = new QPlainTextEdit(m_outputDock);
    m_outputLog->setReadOnly(true);
    m_outputLog->setMaximumBlockCount(2000);
    m_outputLog->setPlaceholderText("Runtime and build output will appear here.");
    m_outputDock->setWidget(m_outputLog);
    addDockWidget(Qt::BottomDockWidgetArea, m_outputDock);
    tabifyDockWidget(m_assetBrowserDock, m_outputDock);
    m_recentUploadsDock->raise();

    if (m_panelsMenu)
    {
        m_panelsMenu->addAction(m_hierarchyDock->toggleViewAction());
        m_panelsMenu->addAction(m_inspectorDock->toggleViewAction());
        m_panelsMenu->addAction(m_assetBrowserDock->toggleViewAction());
        m_panelsMenu->addAction(m_recentUploadsDock->toggleViewAction());
        m_panelsMenu->addAction(m_outputDock->toggleViewAction());
    }
    updateColorButton();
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
    m_refreshingInspector = false;
    updateColorButton();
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
    if (choice == QMessageBox::Discard)
    {
        m_pendingAssetRemovals.clear();
        return true;
    }
    return false;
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

    applyPendingAssetRemovals();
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

    applyPendingAssetRemovals();
    refreshRecentUploads();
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

bool EditorMainWindow::resolveSceneAssetPath(const QString& relativePath,
                                                   QString* absolutePath) const
{
    if (!m_document || m_document->filePath().isEmpty() || absolutePath == nullptr ||
        !relativePath.startsWith(QStringLiteral("Assets/")) ||
        relativePath.contains(QLatin1Char('\\')) || relativePath.contains(QLatin1Char(':')))
        return false;

    const QStringList components = relativePath.split(QLatin1Char('/'));
    if (components.contains(QStringLiteral("..")) ||
        QDir::cleanPath(relativePath) != relativePath)
        return false;

    const QString sceneDirectory = QFileInfo(m_document->filePath()).absolutePath();
    const QString canonicalScene = QFileInfo(sceneDirectory).canonicalFilePath();
    const QString canonicalAssets = QFileInfo(QDir(sceneDirectory).filePath(
        QStringLiteral("Assets"))).canonicalFilePath();
    const QString canonicalTarget = QFileInfo(QDir(sceneDirectory).filePath(
        relativePath)).canonicalFilePath();
    if (canonicalScene.isEmpty() || canonicalAssets.isEmpty() || canonicalTarget.isEmpty())
        return false;

    const QString separator = QDir::separator();
    const auto sensitivity =
#ifdef Q_OS_WIN
        Qt::CaseInsensitive;
#else
        Qt::CaseSensitive;
#endif
    if (!canonicalAssets.startsWith(canonicalScene + separator, sensitivity) ||
        !canonicalTarget.startsWith(canonicalAssets + separator, sensitivity) ||
        !QFileInfo(canonicalTarget).isFile())
        return false;

    *absolutePath = canonicalTarget;
    return true;
}

void EditorMainWindow::refreshRecentUploads()
{
    if (!m_recentUploadsList)
        return;
    m_recentUploadsList->clear();

    if (!m_document || m_document->filePath().isEmpty())
    {
        auto* empty = new QListWidgetItem("Save this scene to view its Assets folder.");
        empty->setFlags(Qt::NoItemFlags);
        m_recentUploadsList->addItem(empty);
        return;
    }

    const QString assetsPath = QDir(QFileInfo(m_document->filePath()).absolutePath())
        .filePath(QStringLiteral("Assets"));
    QDir assets(assetsPath);
    if (!assets.exists())
    {
        auto* empty = new QListWidgetItem("No uploaded images yet.");
        empty->setFlags(Qt::NoItemFlags);
        m_recentUploadsList->addItem(empty);
        return;
    }

    const QFileInfoList allFiles = assets.entryInfoList(
        QDir::Files | QDir::NoSymLinks, QDir::Time);
    QFileInfoList files;
    const QStringList supportedExtensions = {
        QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
        QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("webp")
    };
    for (const QFileInfo& info : allFiles)
        if (supportedExtensions.contains(info.suffix(), Qt::CaseInsensitive))
            files.push_back(info);
    if (files.isEmpty())
    {
        auto* empty = new QListWidgetItem("No uploaded images yet.");
        empty->setFlags(Qt::NoItemFlags);
        m_recentUploadsList->addItem(empty);
        return;
    }

    for (const QFileInfo& info : files)
    {
        QImageReader reader(info.absoluteFilePath());
        reader.setAutoTransform(true);
        const QImage image = reader.read();
        QIcon icon;
        QString dimensions = QStringLiteral("Image preview unavailable");
        if (!image.isNull())
        {
            icon = QIcon(QPixmap::fromImage(image.scaled(
                64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            dimensions = QStringLiteral("%1 × %2").arg(image.width()).arg(image.height());
        }
        const QString label = QStringLiteral("%1\n%2 • %3 KB")
            .arg(info.fileName(), dimensions)
            .arg((info.size() + 1023) / 1024);
        bool pendingRemoval = false;
        for (const PendingAssetRemoval& pending : m_pendingAssetRemovals)
            if (pending.scenePath == QFileInfo(m_document->filePath()).absoluteFilePath() &&
                pending.relativePath == QStringLiteral("Assets/") + info.fileName())
                pendingRemoval = true;
        const QString displayLabel = pendingRemoval
            ? label + QStringLiteral("\nPending removal after Save")
            : label;
        auto* item = new QListWidgetItem(icon, displayLabel);
        item->setToolTip(info.absoluteFilePath());
        item->setData(Qt::UserRole, QStringLiteral("Assets/") + info.fileName());
        m_recentUploadsList->addItem(item);
    }
}

void EditorMainWindow::removeRecentUpload(const QString& relativePath)
{
    for (const SceneObject& object : m_document->objects())
    {
        if (object.shape == QStringLiteral("sprite") && object.assetPath == relativePath)
        {
            QMessageBox::information(this, "Asset is still in use",
                "This image is referenced by a scene object. Delete that sprite reference first.");
            return;
        }
    }

    QString absolutePath;
    if (!resolveSceneAssetPath(relativePath, &absolutePath))
    {
        QMessageBox::warning(this, "Cannot remove asset",
            "The selected file is not a regular file inside this scene's Assets folder.");
        return;
    }
    if (m_document->isModified())
    {
        const auto answer = QMessageBox::question(this, "Save Scene Before Removing Asset",
            "The scene has unsaved changes. Save them before deleting this unused file?",
            QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Save);
        if (answer != QMessageBox::Save || !saveScene())
            return;
        if (!QFileInfo::exists(absolutePath))
        {
            statusBar()->showMessage("The image was already removed after the scene was saved.", 5000);
            refreshRecentUploads();
            return;
        }
        if (!resolveSceneAssetPath(relativePath, &absolutePath))
            return;
        for (const SceneObject& object : m_document->objects())
        {
            if (object.shape == QStringLiteral("sprite") && object.assetPath == relativePath)
            {
                QMessageBox::information(this, "Asset is still in use",
                    "The saved scene still references this image. It cannot be removed.");
                return;
            }
        }
    }

    if (QMessageBox::question(this, "Remove Asset",
        QStringLiteral("Permanently remove %1 from this scene's Assets folder?")
            .arg(QFileInfo(absolutePath).fileName()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (!QFile::remove(absolutePath))
    {
        QMessageBox::warning(this, "Could not remove asset",
            "The image file could not be deleted. Check file permissions and try again.");
        return;
    }
    refreshRecentUploads();
    statusBar()->showMessage("Unused asset removed.", 4000);
}

void EditorMainWindow::applyPendingAssetRemovals()
{
    if (m_pendingAssetRemovals.isEmpty())
        return;

    const QString currentScenePath = m_document
        ? QFileInfo(m_document->filePath()).absoluteFilePath()
        : QString();
    for (const PendingAssetRemoval& pending : std::as_const(m_pendingAssetRemovals))
    {
        if (pending.scenePath != currentScenePath)
        {
            statusBar()->showMessage(
                "An unused image was kept because the scene was saved to a different path.", 6000);
            continue;
        }

        bool stillReferenced = false;
        for (const SceneObject& object : m_document->objects())
        {
            if (object.shape == QStringLiteral("sprite") &&
                object.assetPath == pending.relativePath)
            {
                stillReferenced = true;
                break;
            }
        }
        if (stillReferenced)
            continue;

        QString currentAssetPath;
        if (!resolveSceneAssetPath(pending.relativePath, &currentAssetPath))
            continue;
        if (QFileInfo(currentAssetPath).canonicalFilePath() !=
            QFileInfo(pending.absolutePath).canonicalFilePath())
            continue;

        if (!QFile::remove(currentAssetPath))
            QMessageBox::warning(this, "Could not remove sprite image",
                QStringLiteral("The scene was saved, but this unused image could not be removed: %1")
                    .arg(QFileInfo(currentAssetPath).fileName()));
    }

    m_pendingAssetRemovals.clear();
    refreshRecentUploads();
}

void EditorMainWindow::deleteSelectedObject()
{
    if (m_selectedId.isEmpty())
        return;

    const SceneObject* selected = m_document->find(m_selectedId);
    if (!selected)
        return;

    const QString assetPath = selected->shape == QStringLiteral("sprite")
        ? selected->assetPath : QString();
    bool sharedAsset = false;
    if (!assetPath.isEmpty())
    {
        for (const SceneObject& object : m_document->objects())
        {
            if (object.id != m_selectedId && object.shape == QStringLiteral("sprite") &&
                object.assetPath == assetPath)
            {
                sharedAsset = true;
                break;
            }
        }
    }

    bool removeAssetFile = false;
    QString absoluteAssetPath;
    if (!assetPath.isEmpty() && sharedAsset)
    {
        statusBar()->showMessage("The image file is kept because another sprite still uses it.", 6000);
    }
    else if (!assetPath.isEmpty() && resolveSceneAssetPath(assetPath, &absoluteAssetPath))
    {
        removeAssetFile = QMessageBox::question(this, "Delete Sprite",
            "Delete this sprite from the scene and also remove its unused copied image from Assets?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    }
    else if (!assetPath.isEmpty())
    {
        statusBar()->showMessage("Sprite removed from the scene; its image file was kept because it is outside the managed Assets folder.", 6000);
    }

    m_document->removeObject(m_selectedId);
    m_selectedId.clear();
    m_sceneViewport->setSelectedObject(QString());
    refreshHierarchy();
    refreshInspector();

    if (removeAssetFile)
    {
        m_pendingAssetRemovals.push_back({
            QFileInfo(m_document->filePath()).absoluteFilePath(),
            assetPath,
            absoluteAssetPath
        });
    }
    refreshRecentUploads();
    updateWindowTitle();
}

void EditorMainWindow::updateColorButton()
{
    if (!m_colorButton)
        return;
    const SceneObject* object = m_document ? m_document->find(m_selectedId) : nullptr;
    const bool editable = object != nullptr && object->shape != QStringLiteral("sprite");
    m_colorButton->setEnabled(editable);
    if (!editable)
    {
        m_colorButton->setText("Default");
        m_colorButton->setStyleSheet(QString());
        return;
    }

    const QColor color(object->fillColor);
    if (!color.isValid())
    {
        m_colorButton->setText("Default");
        m_colorButton->setStyleSheet(QString());
    }
    else
    {
        m_colorButton->setText(color.name(QColor::HexRgb).toUpper());
        m_colorButton->setStyleSheet(QStringLiteral(
            "QPushButton { background-color: %1; color: %2; padding: 3px; }")
            .arg(color.name(QColor::HexRgb),
                 color.lightness() < 128 ? QStringLiteral("#FFFFFF") : QStringLiteral("#000000")));
    }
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
