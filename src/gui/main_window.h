#pragma once
#include <QMainWindow>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QWidget>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QLabel>
#include <memory>

#include "visualization_2d.h"
#include "visualization_3d.h"
#include "charts.h"
#include "report_viewer.h"
#include "view_models.h"

namespace scsp::app {
class IGuiBackend;
}

namespace scsp::gui {

class MainWindow : public QMainWindow {
private:
    Q_OBJECT

public:
    MainWindow(std::unique_ptr<scsp::app::IGuiBackend> backend, QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onOpenScenario();
    void onSaveScenario();
    void onRunSimulation();
    void onGenerateWalker();
    void onExportResults();
    void onHelpAbout();

private:
    void createMenuBar();
    void createToolBar();
    void createStatusBar();
    void createCentralWidget();
    void createLeftPanel();
    void createRightPanel();

    // UI components
    QTabWidget *tabWidget;
    Visualization2D *visualization2D;
    Visualization3D *visualization3D;
    ChartsWidget *chartsWidget;
    ReportViewer *reportViewer;

    QTreeWidget *satelliteTree;
    QTreeWidget *groundTargetTree;

    // Actions
    QAction *openAction;
    QAction *saveAction;
    QAction *runAction;
    QAction *generateAction;
    QAction *exportAction;
    QAction *exitAction;
    QAction *helpAction;
    QAction *aboutAction;

    // Data
    std::unique_ptr<scsp::app::IGuiBackend> backend;
    scsp::gui::ScenarioSummary currentScenario;
};

} // namespace scsp::gui
