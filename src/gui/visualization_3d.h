#pragma once
#include <QWidget>
#include <QTimer>
#include <QVariantList>

#include "view_models.h"

class QQuickWidget;
class QQuickItem;

namespace scsp::gui {

class Visualization3D : public QWidget {
private:
    Q_OBJECT

public:
    Visualization3D(QWidget *parent = nullptr);
    ~Visualization3D();

    void setEphemerisData(const scsp::gui::Ephemeris &eph);
    void startAnimation();
    void stopAnimation();
    void setTimeStep(double step);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onAnimationTimer();

private:
    void setupScene();
    void updateSatellitePositions();

    QQuickWidget *quickWidget = nullptr;
    QQuickItem *sceneRoot = nullptr;

    // Data
    scsp::gui::Ephemeris ephemerisData;
    double currentTime = 0.0;
    double animationStep = 1.0;
    bool isAnimating = false;

    // Animation timer
    QTimer *animationTimer;
};

} // namespace scsp::gui
