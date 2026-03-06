#include <QApplication>
#include "main_window.h"
#include "../app/gui_backend.h"

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    
    // Set application attributes
    QApplication::setApplicationName("SCSP");
    QApplication::setApplicationVersion("1.0");
    QApplication::setOrganizationName("SCSP Team");
    
    // Create and show main window
    scsp::gui::MainWindow w(scsp::app::createGuiBackend());
    w.show();
    
    return a.exec();
}
