#pragma once
#include <QWidget>
#include <QVBoxLayout>
#include <QTabWidget>
#include <QtCharts>

namespace scsp::gui {

class ChartsWidget : public QWidget {
private:
    Q_OBJECT

public:
    ChartsWidget(QWidget *parent = nullptr);
    ~ChartsWidget();

    void setDOPData(const std::vector<std::pair<double, double>> &pdopData, 
                   const std::vector<std::pair<double, double>> &gdopData);
    void setCoverageData(const std::vector<std::pair<std::string, double>> &coverageData);
    void setSatelliteCountData(int totalSats, int visibleSats);

private:
    void createDOPChart();
    void createCoverageChart();
    void createSatelliteCountChart();

    // UI components
    QTabWidget *tabWidget;
    QChartView *dopChartView;
    QChartView *coverageChartView;
    QChartView *satCountChartView;

    // Chart data
    QLineSeries *pdopSeries;
    QLineSeries *gdopSeries;
    QBarSeries *coverageSeries;
    QPieSeries *satCountSeries;
};

} // namespace scsp::gui