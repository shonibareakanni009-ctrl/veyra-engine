/**
 * @file editor_main_window.h
 * @brief Declares the dockable Veyra scene editor and its editing commands.
 *
 * The main window owns the scene document and all editor widgets. The
 * hierarchy, inspector and viewport are synchronized views of that document.
 */
#pragma once

#include <QMainWindow>
#include <QRect>
#include <memory>
#include <array>

class QAction;
class QCloseEvent;
class QDockWidget;
class QPlainTextEdit;
class QProcess;
class QDoubleSpinBox;
class QTreeWidget;
class QListWidget;
class QMenu;
class QPushButton;
class QBoxLayout;

namespace Veyra
{
class SceneDocument;
class SceneViewport;

class EditorMainWindow final : public QMainWindow
{
public:
    explicit EditorMainWindow(QWidget* parent = nullptr);
    ~EditorMainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void createMenus();
    void createToolbar();
    void createDockPanels();
    void restoreWindowLayout();
    void resetWindowLayout();
    void refreshRecentUploads();
    void removeSelectedRecentUpload();
    QString sceneAssetsDirectory() const;
    bool resolveSceneAssetPath(const QString& relativePath, QString* absolutePath) const;
    int assetReferenceCount(const QString& relativePath, const QString& excludingObjectId = {}) const;
    void refreshHierarchy();
    void selectObject(const QString& id);
    void refreshInspector();
    void updateWindowTitle();
    bool confirmDiscardChanges();
    void newScene();
    void openScene();
    bool saveScene();
    bool saveSceneAs();
    void addSceneObject();
    void importSprite();
    void deleteSelectedObject();
    void runScene();
    void stopRuntime();
    QString resolveRuntimeExecutable() const;
    void appendRuntimeOutput(const QString& text);
    void updateRuntimeActions();
    QDockWidget* createInformationDock(const QString& title,
                                       const QString& objectName,
                                       const QString& description);
    void configureDockWidget(QDockWidget* dock);
    void installDockTitleBar(QDockWidget* dock);
    void moveDockToArea(QDockWidget* dock, Qt::DockWidgetArea area);
    void maximizeDock(QDockWidget* dock);
    void restoreMaximizedDock();
    void updateInspectorLayout();

    std::unique_ptr<SceneDocument> m_document;
    SceneViewport* m_sceneViewport = nullptr;
    QTreeWidget* m_hierarchy = nullptr;
    QDockWidget* m_inspectorDock = nullptr;
    QDockWidget* m_hierarchyDock = nullptr;
    QDockWidget* m_assetBrowserDock = nullptr;
    QDockWidget* m_recentUploadsDock = nullptr;
    QMenu* m_panelsMenu = nullptr;
    QListWidget* m_recentUploadsList = nullptr;
    QPushButton* m_removeRecentUploadButton = nullptr;
    QBoxLayout* m_inspectorForm = nullptr;
    std::array<QWidget*, 7> m_transformColumns{};
    QDoubleSpinBox* m_transformFields[7]{};
    QString m_selectedId;
    bool m_refreshingInspector = false;
    QProcess* m_runtimeProcess = nullptr;
    QAction* m_runSceneAction = nullptr;
    QAction* m_stopRuntimeAction = nullptr;
    QPlainTextEdit* m_outputLog = nullptr;
    QPushButton* m_colorButton = nullptr;
    QDockWidget* m_outputDock = nullptr;
    QDockWidget* m_maximizedDock = nullptr;
    Qt::DockWidgetArea m_maximizedOriginalArea = Qt::NoDockWidgetArea;
    QRect m_maximizedOriginalGeometry;
    bool m_maximizedWasFloating = false;
};
} // namespace Veyra
