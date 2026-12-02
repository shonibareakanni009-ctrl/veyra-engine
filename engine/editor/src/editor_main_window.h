/**
 * @file editor_main_window.h
 * @brief Declares the dockable Veyra scene editor and its editing commands.
 *
 * The main window owns the scene document and all editor widgets. The
 * hierarchy, inspector and viewport are synchronized views of that document.
 */
#pragma once

#include <QMainWindow>
#include <QVector>
#include <memory>

class QAction;
class QCloseEvent;
class QDockWidget;
class QPlainTextEdit;
class QListWidget;
class QPushButton;
class QMenu;
class QProcess;
class QDoubleSpinBox;
class QTreeWidget;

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
    struct PendingAssetRemoval
    {
        QString scenePath;
        QString relativePath;
        QString absolutePath;
    };

    void createMenus();
    void createToolbar();
    void createDockPanels();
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
    void refreshRecentUploads();
    void removeRecentUpload(const QString& relativePath);
    void applyPendingAssetRemovals();
    bool resolveSceneAssetPath(const QString& relativePath, QString* absolutePath) const;
    void updateColorButton();
    void runScene();
    void stopRuntime();
    QString resolveRuntimeExecutable() const;
    void appendRuntimeOutput(const QString& text);
    void updateRuntimeActions();
    QDockWidget* createInformationDock(const QString& title,
                                       const QString& objectName,
                                       const QString& description);

    std::unique_ptr<SceneDocument> m_document;
    SceneViewport* m_sceneViewport = nullptr;
    QTreeWidget* m_hierarchy = nullptr;
    QDockWidget* m_hierarchyDock = nullptr;
    QDockWidget* m_inspectorDock = nullptr;
    QDockWidget* m_assetBrowserDock = nullptr;
    QDockWidget* m_recentUploadsDock = nullptr;
    QDockWidget* m_outputDock = nullptr;
    QMenu* m_panelsMenu = nullptr;
    QListWidget* m_recentUploadsList = nullptr;
    QPushButton* m_colorButton = nullptr;
    QVector<PendingAssetRemoval> m_pendingAssetRemovals;
    QDoubleSpinBox* m_transformFields[7]{};
    QString m_selectedId;
    bool m_refreshingInspector = false;
    QProcess* m_runtimeProcess = nullptr;
    QAction* m_runSceneAction = nullptr;
    QAction* m_stopRuntimeAction = nullptr;
    QPlainTextEdit* m_outputLog = nullptr;
};
} // namespace Veyra
