#include "visualization_3d.h"

#include <QQuickWidget>
#include <QQuickItem>
#include <QResizeEvent>
#include <QUrl>
#include <QVBoxLayout>
#include <QtQml/QQmlError>

#include <algorithm>
#include <cmath>

namespace scsp::gui {

Visualization3D::Visualization3D(QWidget *parent) : QWidget(parent) {
    quickWidget = new QQuickWidget(this);
    quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    quickWidget->setClearColor(QColor(8, 12, 18));

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(quickWidget);
    setLayout(layout);

    setupScene();

    animationTimer = new QTimer(this);
    connect(animationTimer, &QTimer::timeout, this, &Visualization3D::onAnimationTimer);
    animationTimer->setInterval(50);
}

Visualization3D::~Visualization3D() {
    delete animationTimer;
}

void Visualization3D::setupScene() {
    quickWidget->setSource(QUrl("qrc:/qml/OrbitView.qml"));
    if (quickWidget->status() == QQuickWidget::Error) {
        const auto errors = quickWidget->errors();
        QString msg = "Failed to load Quick3D scene:";
        for (const QQmlError &err : errors) {
            msg += "\n - " + err.toString();
        }
        qWarning("%s", msg.toUtf8().constData());
        return;
    }
    sceneRoot = quickWidget->rootObject();
}

void Visualization3D::setEphemerisData(const scsp::gui::Ephemeris &eph) {
    ephemerisData = eph;
    currentTime = 0.0;
    updateSatellitePositions();
}

void Visualization3D::startAnimation() {
    isAnimating = true;
    animationTimer->start();
}

void Visualization3D::stopAnimation() {
    isAnimating = false;
    animationTimer->stop();
}

void Visualization3D::setTimeStep(double step) {
    animationStep = step;
}

void Visualization3D::updateSatellitePositions() {
    if (!sceneRoot) {
        return;
    }

    QVariantList positions;
    positions.reserve(static_cast<int>(ephemerisData.size()));

    for (const auto &kv : ephemerisData) {
        const auto &samples = kv.second;
        if (samples.empty()) {
            continue;
        }

        size_t closestIdx = 0;
        double minTimeDiff = std::abs(samples[0].t_sec - currentTime);
        for (size_t i = 1; i < samples.size(); ++i) {
            const double timeDiff = std::abs(samples[i].t_sec - currentTime);
            if (timeDiff < minTimeDiff) {
                minTimeDiff = timeDiff;
                closestIdx = i;
            }
        }

        const auto &sample = samples[closestIdx];
        positions.push_back(QVariant::fromValue(
            QVector3D(
                static_cast<float>(sample.position_m.x / 100000.0),
                static_cast<float>(sample.position_m.y / 100000.0),
                static_cast<float>(sample.position_m.z / 100000.0))));
    }

    sceneRoot->setProperty("satellitePositions", positions);
}

void Visualization3D::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (quickWidget) {
        quickWidget->resize(size());
    }
}

void Visualization3D::onAnimationTimer() {
    if (ephemerisData.empty()) {
        return;
    }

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

    updateSatellitePositions();
}

} // namespace scsp::gui
