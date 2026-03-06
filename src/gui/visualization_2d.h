#pragma once
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QMouseEvent>
#include <QWheelEvent>

#include "view_models.h"

namespace scsp::gui {

class Visualization2D : public QWidget {
private:
    Q_OBJECT

public:
    Visualization2D(QWidget *parent = nullptr);
    ~Visualization2D();

    void setEphemerisData(const scsp::gui::Ephemeris &eph);
    void startAnimation();
    void stopAnimation();
    void setTimeStep(double step);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void onAnimationTimer();

private:
    void drawEarth(QPainter &painter);
    void drawSatellites(QPainter &painter);
    void drawGroundTracks(QPainter &painter);
    void drawGrid(QPainter &painter);
    QPointF mercatorProjection(double lat, double lon, double scale);

    // Data
    scsp::gui::Ephemeris ephemerisData;
    double currentTime = 0.0;
    double animationStep = 1.0;
    bool isAnimating = false;

    // View parameters
    double scale = 1.0;
    double offsetX = 0.0;
    double offsetY = 0.0;
    bool isDragging = false;
    QPoint lastMousePos;

    // Earth map
    QImage earthMap;

    // Animation timer
    QTimer *animationTimer;
};

} // namespace scsp::gui
