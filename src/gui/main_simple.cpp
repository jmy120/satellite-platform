#include <QApplication>
#include <QMainWindow>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    
    // Set application attributes
    QApplication::setApplicationName("SCSP");
    QApplication::setApplicationVersion("1.0");
    QApplication::setOrganizationName("SCSP Team");
    
    // Create a simple main window
    QMainWindow w;
    w.setWindowTitle("SCSP - Satellite Constellation Simulation Platform");
    w.setGeometry(100, 100, 800, 600);
    
    // Create central widget
    QWidget *centralWidget = new QWidget(&w);
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->addWidget(new QLabel("SCSP - Satellite Constellation Simulation Platform", &w));
    mainLayout->addWidget(new QLabel("Ready", &w));
    w.setCentralWidget(centralWidget);
    
    // Show main window
    w.show();
    
    return a.exec();
}