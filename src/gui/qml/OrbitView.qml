import QtQuick
import QtQuick3D

Item {
    id: root
    property var satellitePositions: []
    anchors.fill: parent

    View3D {
        anchors.fill: parent

        PerspectiveCamera {
            id: camera
            position: Qt.vector3d(0, 80, 240)
            eulerRotation.x: -15
            clipNear: 1
            clipFar: 5000
        }

        camera: camera

        DirectionalLight {
            eulerRotation.x: -30
            eulerRotation.y: 30
            brightness: 1.2
        }

        DirectionalLight {
            eulerRotation.x: 45
            eulerRotation.y: -40
            brightness: 0.5
        }

        Model {
            source: "#Sphere"
            scale: Qt.vector3d(63.71, 63.71, 63.71)
            materials: DefaultMaterial {
                diffuseColor: "#1f77d0"
                specularAmount: 0.25
            }
        }

        Repeater3D {
            model: root.satellitePositions.length
            delegate: Model {
                source: "#Sphere"
                scale: Qt.vector3d(1.2, 1.2, 1.2)
                position: root.satellitePositions[index]
                materials: DefaultMaterial {
                    diffuseColor: "#ffd95a"
                }
            }
        }
    }
}
