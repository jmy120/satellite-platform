#include "visualization_2d.h"
#include <QDebug>
#include <cmath>

namespace scsp::gui {

Visualization2D::Visualization2D(QWidget *parent) : QWidget(parent) {
    setMinimumSize(600, 400);
    setMouseTracking(true);
    
    // Load earth map
    // Note: In a real application, you would load this from a file
    // For now, we'll create a simple world map using QImage
    earthMap = QImage(1024, 512, QImage::Format_RGB32);
    earthMap.fill(QColor(0, 100, 200)); // Blue oceans
    
    // Draw some continents (simplified)
    QPainter mapPainter(&earthMap);
    mapPainter.setBrush(QColor(34, 139, 34)); // Green land
    
    // Draw Africa
    QPainterPath africaPath;
    africaPath.moveTo(512, 200);
    africaPath.lineTo(580, 150);
    africaPath.lineTo(620, 180);
    africaPath.lineTo(650, 220);
    africaPath.lineTo(630, 280);
    africaPath.lineTo(580, 320);
    africaPath.lineTo(512, 280);
    africaPath.closeSubpath();
    mapPainter.drawPath(africaPath);
    
    // Draw Europe
    QPainterPath europePath;
    europePath.moveTo(450, 120);
    europePath.lineTo(512, 100);
    europePath.lineTo(530, 140);
    europePath.lineTo(480, 160);
    europePath.closeSubpath();
    mapPainter.drawPath(europePath);
    
    // Draw Asia
    QPainterPath asiaPath;
    asiaPath.moveTo(512, 80);
    asiaPath.lineTo(700, 60);
    asiaPath.lineTo(750, 150);
    asiaPath.lineTo(700, 220);
    asiaPath.lineTo(580, 200);
    asiaPath.closeSubpath();
    mapPainter.drawPath(asiaPath);
    
    // Draw North America
    QPainterPath northAmericaPath;
    northAmericaPath.moveTo(200, 80);
    northAmericaPath.lineTo(350, 100);
    northAmericaPath.lineTo(320, 180);
    northAmericaPath.lineTo(250, 160);
    northAmericaPath.closeSubpath();
    mapPainter.drawPath(northAmericaPath);
    
    // Draw South America
    QPainterPath southAmericaPath;
    southAmericaPath.moveTo(280, 200);
    southAmericaPath.lineTo(320, 220);
    southAmericaPath.lineTo(300, 300);
    southAmericaPath.lineTo(260, 280);
    southAmericaPath.closeSubpath();
    mapPainter.drawPath(southAmericaPath);
    
    animationTimer = new QTimer(this);
    connect(animationTimer, &QTimer::timeout, this, &Visualization2D::onAnimationTimer);
    animationTimer->setInterval(50); // 20 FPS
}

Visualization2D::~Visualization2D() {
    delete animationTimer;
}

void Visualization2D::setEphemerisData(const scsp::gui::Ephemeris &eph) {
    ephemerisData = eph;
    currentTime = 0.0;
    update();
}

void Visualization2D::startAnimation() {
    isAnimating = true;
    animationTimer->start();
}

void Visualization2D::stopAnimation() {
    isAnimating = false;
    animationTimer->stop();
}

void Visualization2D::setTimeStep(double step) {
    animationStep = step;
}

void Visualization2D::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // Set background
    painter.fillRect(rect(), Qt::black);
    
    // Save transform
    painter.save();
    
    // Apply view transformation
    painter.translate(width() / 2 + offsetX, height() / 2 + offsetY);
    painter.scale(scale, scale);
    
    // Draw components
    drawGrid(painter);
    drawEarth(painter);
    drawGroundTracks(painter);
    drawSatellites(painter);
    
    // Restore transform
    painter.restore();
    
    // Draw info text
    painter.setPen(Qt::white);
    painter.drawText(10, 20, QString("Time: %1 sec").arg(currentTime));
    painter.drawText(10, 40, QString("Scale: %1x").arg(scale));
    painter.drawText(10, 60, QString("Satellites: %1").arg(ephemerisData.size()));
}

void Visualization2D::drawEarth(QPainter &painter) {
    // Draw a simple test rectangle to verify the method is being called
    painter.setBrush(QColor(255, 0, 0)); // Red color
    painter.setPen(Qt::NoPen);
    painter.drawRect(-100, -100, 200, 200);
    
    // Draw some text to verify
    painter.setPen(Qt::white);
    painter.drawText(0, 0, "Test Earth");
}

void Visualization2D::drawSatellites(QPainter &painter) {
    double mapScale = 0.3 * scale; // Adjust scale factor for better visibility
    
    painter.setPen(Qt::NoPen);
    
    for (const auto &kv : ephemerisData) {
        const auto &samples = kv.second;
        
        // Find the closest sample to current time
        size_t closestIdx = 0;
        double minTimeDiff = std::abs(samples[0].t_sec - currentTime);
        
        for (size_t i = 1; i < samples.size(); ++i) {
            double timeDiff = std::abs(samples[i].t_sec - currentTime);
            if (timeDiff < minTimeDiff) {
                minTimeDiff = timeDiff;
                closestIdx = i;
            }
        }
        
        const auto &sample = samples[closestIdx];
        
        // Convert ECI to geodetic coordinates
        // Simple approximation for demonstration
        double lat = 30.0 * std::sin(sample.position_m.x / 1e7);
        double lon = 60.0 * std::sin(sample.position_m.y / 1e7);
        // Use Mercator projection
        QPointF pos = mercatorProjection(lat, lon, mapScale);
        
        // Draw satellite
        painter.setBrush(Qt::yellow);
        painter.drawEllipse(pos, 5, 5);
        
        // Draw satellite name
        painter.setPen(Qt::white);
        painter.drawText(QPoint(pos.x() + 10, pos.y() - 10), QString::fromStdString(kv.first));
    }
}

void Visualization2D::drawGroundTracks(QPainter &painter) {
    double mapScale = 0.3 * scale; // Adjust scale factor for better visibility
    
    painter.setPen(QPen(Qt::green, 1, Qt::DotLine));
    
    for (const auto &kv : ephemerisData) {
        const auto &samples = kv.second;
        QPainterPath path;
        
        for (size_t i = 0; i < samples.size(); ++i) {
            const auto &sample = samples[i];
            
            // Convert ECI to geodetic coordinates
            // Simple approximation for demonstration
            double lat = 30.0 * std::sin(sample.position_m.x / 1e7);
            double lon = 60.0 * std::sin(sample.position_m.y / 1e7);
            
            // Use Mercator projection
            QPointF pos = mercatorProjection(lat, lon, mapScale);
            
            if (i == 0) {
                path.moveTo(pos);
            } else {
                path.lineTo(pos);
            }
        }
        
        painter.drawPath(path);
    }
}

void Visualization2D::drawGrid(QPainter &painter) {
    const int gridSize = 50;
    const int gridCount = 10;
    
    painter.setPen(QColor(50, 50, 50));
    
    for (int i = -gridCount; i <= gridCount; ++i) {
        int x = i * gridSize;
        painter.drawLine(QPoint(x, -gridCount * gridSize), QPoint(x, gridCount * gridSize));
    }
    
    for (int i = -gridCount; i <= gridCount; ++i) {
        int y = i * gridSize;
        painter.drawLine(QPoint(-gridCount * gridSize, y), QPoint(gridCount * gridSize, y));
    }
}

void Visualization2D::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        isDragging = true;
        lastMousePos = event->pos();
    }
}

void Visualization2D::mouseMoveEvent(QMouseEvent *event) {
    if (isDragging) {
        QPoint delta = event->pos() - lastMousePos;
        offsetX += delta.x();
        offsetY += delta.y();
        lastMousePos = event->pos();
        update();
    }
}

void Visualization2D::wheelEvent(QWheelEvent *event) {
    double scaleFactor = 1.1;
    if (event->angleDelta().y() < 0) {
        scaleFactor = 1.0 / scaleFactor;
    }
    
    scale *= scaleFactor;
    // Limit scale
    scale = std::max(0.1, std::min(scale, 10.0));
    update();
}

QPointF Visualization2D::mercatorProjection(double lat, double lon, double scale) {
    // Convert latitude and longitude to Mercator projection
    // lon: -180 to 180 degrees
    // lat: -85.0511 to 85.0511 degrees (Mercator limit)
    
    // Clamp latitude to Mercator limit
    double clampedLat = std::max(-85.0511, std::min(85.0511, lat));
    
    // Mercator projection equations
    double x = (lon + 180.0) / 360.0 * earthMap.width();
    double y = (1.0 - std::log(std::tan(M_PI / 4.0 + clampedLat * M_PI / 180.0 / 2.0)) / M_PI) / 2.0 * earthMap.height();
    
    // Apply scale and offset
    return QPointF(x * scale, y * scale);
}

void Visualization2D::onAnimationTimer() {
    if (!ephemerisData.empty()) {
        // Find maximum time
        double maxTime = 0.0;
        for (const auto &kv : ephemerisData) {
            if (!kv.second.empty()) {
                maxTime = std::max(maxTime, kv.second.back().t_sec);
            }
        }
        
        currentTime += animationStep;
        if (currentTime > maxTime) {
            currentTime = 0.0;
        }
        
        update();
    }
}

} // namespace scsp::gui
