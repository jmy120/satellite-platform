#include "charts.h"
#include <QtCharts/QChart>
#include <QtCharts/QLegend>
#include <QtCharts/QLineSeries>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QCategoryAxis>
#include <QtCharts/QValueAxis>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>

namespace scsp::gui {

ChartsWidget::ChartsWidget(QWidget *parent) : QWidget(parent) {
    // Create main layout
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    
    // Create tab widget
    tabWidget = new QTabWidget(this);
    mainLayout->addWidget(tabWidget);
    
    // Create charts
    createDOPChart();
    createCoverageChart();
    createSatelliteCountChart();
    
    setLayout(mainLayout);
}

ChartsWidget::~ChartsWidget() {
}

void ChartsWidget::createDOPChart() {
    // Create chart
    QChart *chart = new QChart();
    chart->setTitle("DOP Analysis");
    chart->setAnimationOptions(QChart::AllAnimations);
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);
    
    // Create series
    pdopSeries = new QLineSeries();
    pdopSeries->setName("PDOP");
    pdopSeries->setColor(QColor(255, 0, 0));
    
    gdopSeries = new QLineSeries();
    gdopSeries->setName("GDOP");
    gdopSeries->setColor(QColor(0, 0, 255));
    
    // Add series to chart
    chart->addSeries(pdopSeries);
    chart->addSeries(gdopSeries);
    
    // Create axes
    QValueAxis *xAxis = new QValueAxis();
    xAxis->setTitleText("Time (hours)");
    xAxis->setLabelFormat("%.1f");
    
    QValueAxis *yAxis = new QValueAxis();
    yAxis->setTitleText("DOP Value");
    yAxis->setLabelFormat("%.2f");
    yAxis->setMin(0);
    yAxis->setMax(10);
    
    // Add axes to chart
    chart->addAxis(xAxis, Qt::AlignBottom);
    chart->addAxis(yAxis, Qt::AlignLeft);
    
    pdopSeries->attachAxis(xAxis);
    pdopSeries->attachAxis(yAxis);
    gdopSeries->attachAxis(xAxis);
    gdopSeries->attachAxis(yAxis);
    
    // Create chart view
    dopChartView = new QChartView(chart);
    dopChartView->setRenderHint(QPainter::Antialiasing);
    
    // Add to tab widget
    tabWidget->addTab(dopChartView, "DOP Analysis");
}

void ChartsWidget::createCoverageChart() {
    // Create chart
    QChart *chart = new QChart();
    chart->setTitle("Coverage Analysis");
    chart->setAnimationOptions(QChart::AllAnimations);
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);
    
    // Create series
    coverageSeries = new QBarSeries();
    
    // Add series to chart
    chart->addSeries(coverageSeries);
    
    // Create axes
    QCategoryAxis *xAxis = new QCategoryAxis();
    xAxis->setTitleText("Ground Target");
    
    QValueAxis *yAxis = new QValueAxis();
    yAxis->setTitleText("Coverage Percentage (%)");
    yAxis->setLabelFormat("%.0f");
    yAxis->setMin(0);
    yAxis->setMax(100);
    
    // Add axes to chart
    chart->addAxis(xAxis, Qt::AlignBottom);
    chart->addAxis(yAxis, Qt::AlignLeft);
    
    coverageSeries->attachAxis(xAxis);
    coverageSeries->attachAxis(yAxis);
    
    // Create chart view
    coverageChartView = new QChartView(chart);
    coverageChartView->setRenderHint(QPainter::Antialiasing);
    
    // Add to tab widget
    tabWidget->addTab(coverageChartView, "Coverage Analysis");
}

void ChartsWidget::createSatelliteCountChart() {
    // Create chart
    QChart *chart = new QChart();
    chart->setTitle("Satellite Count");
    chart->setAnimationOptions(QChart::AllAnimations);
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);
    
    // Create series
    satCountSeries = new QPieSeries();
    
    // Add series to chart
    chart->addSeries(satCountSeries);
    
    // Create chart view
    satCountChartView = new QChartView(chart);
    satCountChartView->setRenderHint(QPainter::Antialiasing);
    
    // Add to tab widget
    tabWidget->addTab(satCountChartView, "Satellite Count");
}

void ChartsWidget::setDOPData(const std::vector<std::pair<double, double>> &pdopData, 
                             const std::vector<std::pair<double, double>> &gdopData) {
    // Clear existing data
    pdopSeries->clear();
    gdopSeries->clear();
    
    // Add PDOP data
    for (const auto &data : pdopData) {
        pdopSeries->append(data.first, data.second);
    }
    
    // Add GDOP data
    for (const auto &data : gdopData) {
        gdopSeries->append(data.first, data.second);
    }
    
    // Update axes
    QValueAxis *xAxis = dynamic_cast<QValueAxis*>(dopChartView->chart()->axes(Qt::Horizontal).first());
    if (xAxis) {
        double minX = std::min(pdopData.front().first, gdopData.front().first);
        double maxX = std::max(pdopData.back().first, gdopData.back().first);
        xAxis->setMin(minX);
        xAxis->setMax(maxX);
    }
}

void ChartsWidget::setCoverageData(const std::vector<std::pair<std::string, double>> &coverageData) {
    // Clear existing data
    coverageSeries->clear();
    
    // Create bar set
    QBarSet *set = new QBarSet("Coverage");
    
    // Add coverage data
    QCategoryAxis *xAxis = dynamic_cast<QCategoryAxis*>(coverageChartView->chart()->axes(Qt::Horizontal).first());
    if (xAxis) {
        // Create a new category axis since QCategoryAxis doesn't have clear()
        QCategoryAxis *newXAxis = new QCategoryAxis();
        newXAxis->setTitleText("Ground Target");
        
        for (size_t i = 0; i < coverageData.size(); ++i) {
            const auto &data = coverageData[i];
            *set << data.second;
            newXAxis->append(QString::fromStdString(data.first), i);
        }
        
        newXAxis->setRange(0, coverageData.size() - 1);
        
        // Replace the old axis with the new one
        coverageChartView->chart()->removeAxis(xAxis);
        coverageChartView->chart()->addAxis(newXAxis, Qt::AlignBottom);
        coverageSeries->attachAxis(newXAxis);
        
        delete xAxis;
    }
    
    // Add bar set to series
    coverageSeries->append(set);
}

void ChartsWidget::setSatelliteCountData(int totalSats, int visibleSats) {
    // Clear existing data
    satCountSeries->clear();
    
    // Add satellite count data
    satCountSeries->append("Visible", visibleSats);
    satCountSeries->append("Not Visible", totalSats - visibleSats);
    
    // Set slice colors
    QList<QPieSlice*> slices = satCountSeries->slices();
    if (!slices.isEmpty()) {
        slices[0]->setBrush(QColor(0, 255, 0));
        slices[0]->setLabelVisible(true);
        if (slices.size() > 1) {
            slices[1]->setBrush(QColor(255, 0, 0));
            slices[1]->setLabelVisible(true);
        }
    }
}

} // namespace scsp::gui