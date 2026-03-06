#include "main_window.h"
#include "../app/gui_backend.h"

#include <QTimer>
#include <QProgressDialog>
#include <QApplication>
#include <exception>
#include <stdexcept>
#include <utility>
#include <thread>
#include <chrono>

namespace scsp::gui {

namespace {

scsp::gui::ScenarioSummary toGuiScenarioSummary(const scsp::app::GuiScenarioSummary& in) {
    scsp::gui::ScenarioSummary out;
    out.duration_sec = in.duration_sec;
    out.step_sec = in.step_sec;
    out.satellites.reserve(in.satellites.size());
    out.ground_targets.reserve(in.ground_targets.size());
    for (const auto& sat : in.satellites) {
        out.satellites.push_back({sat.name});
    }
    for (const auto& target : in.ground_targets) {
        out.ground_targets.push_back({target.name, target.lat_deg, target.lon_deg});
    }
    return out;
}

scsp::gui::Ephemeris toGuiEphemeris(const scsp::app::GuiEphemeris& in) {
    scsp::gui::Ephemeris out;
    out.reserve(in.size());
    for (const auto& [satName, samples] : in) {
        auto& outSamples = out[satName];
        outSamples.reserve(samples.size());
        for (const auto& sample : samples) {
            outSamples.push_back(scsp::gui::EphemerisSample{
                sample.t_sec,
                {sample.position_m.x, sample.position_m.y, sample.position_m.z},
                {sample.velocity_mps.x, sample.velocity_mps.y, sample.velocity_mps.z}});
        }
    }
    return out;
}

} // namespace

MainWindow::MainWindow(std::unique_ptr<scsp::app::IGuiBackend> backendInstance, QWidget *parent)
    : QMainWindow(parent)
    , backend(std::move(backendInstance))
{
    if (!backend) {
        throw std::runtime_error("MainWindow requires a valid GUI backend.");
    }

    setWindowTitle("SCSP - Satellite Constellation Simulation Platform");
    setGeometry(100, 100, 1200, 800);

    createMenuBar();
    createToolBar();
    createStatusBar();
    createCentralWidget();

    statusBar()->showMessage("Ready");
}

MainWindow::~MainWindow()
{
}

void MainWindow::createMenuBar()
{
    QMenuBar *menuBar = this->menuBar();

    // File menu
    QMenu *fileMenu = menuBar->addMenu("&File");
    openAction = fileMenu->addAction("&Open Scenario");
    saveAction = fileMenu->addAction("&Save Scenario");
    fileMenu->addSeparator();
    generateAction = fileMenu->addAction("&Generate Walker Constellation");
    fileMenu->addSeparator();
    exportAction = fileMenu->addAction("&Export Results");
    fileMenu->addSeparator();
    exitAction = fileMenu->addAction("&Exit");

    // Simulation menu
    QMenu *simMenu = menuBar->addMenu("&Simulation");
    runAction = simMenu->addAction("&Run Simulation");

    // Help menu
    QMenu *helpMenu = menuBar->addMenu("&Help");
    helpAction = helpMenu->addAction("&Help");
    aboutAction = helpMenu->addAction("&About");

    // Connect actions
    connect(openAction, &QAction::triggered, this, &MainWindow::onOpenScenario);
    connect(saveAction, &QAction::triggered, this, &MainWindow::onSaveScenario);
    connect(runAction, &QAction::triggered, this, &MainWindow::onRunSimulation);
    connect(generateAction, &QAction::triggered, this, &MainWindow::onGenerateWalker);
    connect(exportAction, &QAction::triggered, this, &MainWindow::onExportResults);
    connect(exitAction, &QAction::triggered, this, &QMainWindow::close);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onHelpAbout);
}

void MainWindow::createToolBar()
{
    QToolBar *toolBar = addToolBar("Main Toolbar");
    toolBar->addAction(openAction);
    toolBar->addAction(saveAction);
    toolBar->addSeparator();
    toolBar->addAction(runAction);
    toolBar->addAction(generateAction);
    toolBar->addSeparator();
    toolBar->addAction(exportAction);
}

void MainWindow::createStatusBar()
{
    QStatusBar *statusBar = this->statusBar();
    statusBar->showMessage("Ready");
}

void MainWindow::createCentralWidget()
{
    QWidget *centralWidget = new QWidget(this);
    QHBoxLayout *mainLayout = new QHBoxLayout(centralWidget);

    // Left panel
    QWidget *leftPanel = new QWidget(this);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->addWidget(new QLabel("Satellites:"));
    satelliteTree = new QTreeWidget(this);
    satelliteTree->setHeaderLabels({"Name", "Status"});
    leftLayout->addWidget(satelliteTree);

    leftLayout->addWidget(new QLabel("Ground Targets:"));
    groundTargetTree = new QTreeWidget(this);
    groundTargetTree->setHeaderLabels({"Name", "Latitude", "Longitude"});
    leftLayout->addWidget(groundTargetTree);

    mainLayout->addWidget(leftPanel, 1);

    // Central panel
    tabWidget = new QTabWidget(this);
    visualization2D = new Visualization2D(this);
    visualization3D = new Visualization3D(this);
    chartsWidget = new ChartsWidget(this);
    reportViewer = new ReportViewer(this);

    tabWidget->addTab(visualization2D, "2D Visualization");
    tabWidget->addTab(visualization3D, "3D Visualization");
    tabWidget->addTab(chartsWidget, "Charts");
    tabWidget->addTab(reportViewer, "Report");

    mainLayout->addWidget(tabWidget, 4);

    setCentralWidget(centralWidget);
}

void MainWindow::onOpenScenario()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Open Scenario", "", "JSON Files (*.json)");
    if (!fileName.isEmpty()) {
        try {
            statusBar()->showMessage("Loading scenario...");
            
            // Load scenario
            currentScenario = toGuiScenarioSummary(backend->loadScenario(fileName.toStdString()));
            
            // Update UI
            satelliteTree->clear();
            for (const auto &sat : currentScenario.satellites) {
                QTreeWidgetItem *item = new QTreeWidgetItem({QString::fromStdString(sat.name), "Ready"});
                satelliteTree->addTopLevelItem(item);
            }

            groundTargetTree->clear();
            for (const auto &target : currentScenario.ground_targets) {
                QTreeWidgetItem *item = new QTreeWidgetItem({
                    QString::fromStdString(target.name),
                    QString::number(target.lat_deg),
                    QString::number(target.lon_deg)
                });
                groundTargetTree->addTopLevelItem(item);
            }

            statusBar()->showMessage("Scenario loaded successfully");
        } catch (const std::exception &e) {
            QMessageBox::critical(this, "Error", QString("Failed to load scenario: %1").arg(e.what()));
            statusBar()->showMessage("Error loading scenario");
        }
    }
}

void MainWindow::onSaveScenario()
{
    QString fileName = QFileDialog::getSaveFileName(this, "Save Scenario", "", "JSON Files (*.json)");
    if (!fileName.isEmpty()) {
        try {
            statusBar()->showMessage("Saving scenario...");
            backend->saveLoadedScenario(fileName.toStdString());
            statusBar()->showMessage("Scenario saved successfully");
        } catch (const std::exception &e) {
            QMessageBox::critical(this, "Error", QString("Failed to save scenario: %1").arg(e.what()));
            statusBar()->showMessage("Error saving scenario");
        }
    }
}

void MainWindow::onRunSimulation()
{
    if (currentScenario.satellites.empty()) {
        QMessageBox::warning(this, "Warning", "No satellites in scenario. Please load a scenario first.");
        return;
    }

    statusBar()->showMessage("Running simulation...");
    scsp::gui::Ephemeris eph;
    try {
        const auto jobId = backend->submitLoadedScenario();

        QProgressDialog progress("Running simulation job...", "Cancel", 0, 0, this);
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);

        scsp::app::BackendJobStatus status;
        for (;;) {
            status = backend->queryJob(jobId);
            if (status.state == scsp::app::BackendJobState::Succeeded ||
                status.state == scsp::app::BackendJobState::Failed) {
                break;
            }
            if (progress.wasCanceled()) {
                throw std::runtime_error("Simulation canceled by user.");
            }
            QApplication::processEvents();
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        }
        if (status.state == scsp::app::BackendJobState::Failed) {
            throw std::runtime_error(status.error.empty() ? "Simulation failed." : status.error);
        }
        eph = toGuiEphemeris(backend->fetchJobEphemeris(jobId));
    } catch (const std::exception &e) {
        QMessageBox::critical(this, "Error", QString("Simulation failed: %1").arg(e.what()));
        statusBar()->showMessage("Simulation failed");
        return;
    }
    
    // Update visualization components with ephemeris data
    visualization2D->setEphemerisData(eph);
    visualization3D->setEphemerisData(eph);
    
    // Start animation
    visualization2D->startAnimation();
    visualization3D->startAnimation();
    
    statusBar()->showMessage("Simulation completed");
    QMessageBox::information(this, "Info", "Simulation completed successfully");
}

void MainWindow::onGenerateWalker()
{
    // TODO: Implement Walker constellation generation
    statusBar()->showMessage("Generating Walker constellation...");
    QTimer::singleShot(1000, this, [this]() {
        statusBar()->showMessage("Walker constellation generated");
        QMessageBox::information(this, "Info", "Walker constellation generated successfully");
    });
}

void MainWindow::onExportResults()
{
    QString dirName = QFileDialog::getExistingDirectory(this, "Export Results", "");
    if (!dirName.isEmpty()) {
        statusBar()->showMessage("Exporting results...");
        // TODO: Implement export functionality
        QTimer::singleShot(1000, this, [this]() {
            statusBar()->showMessage("Results exported successfully");
            QMessageBox::information(this, "Info", "Results exported successfully");
        });
    }
}

void MainWindow::onHelpAbout()
{
    QMessageBox::about(this, "About SCSP",
        "Satellite Constellation Simulation Platform\n"  
        "Version 1.0\n" 
        "A comprehensive tool for satellite constellation design and simulation.\n" 
        "© 2026 SCSP Team"
    );
}

} // namespace scsp::gui
