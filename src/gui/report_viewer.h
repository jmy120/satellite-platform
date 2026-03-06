#pragma once
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QFileDialog>
#include <QProgressBar>
#include <QUrl>
#if SCSP_USE_WEBENGINE
#include <QWebEngineView>
#else
#include <QTextBrowser>
#endif

namespace scsp::gui {

class ReportViewer : public QWidget {
    Q_OBJECT

private:

public:
    ReportViewer(QWidget *parent = nullptr);
    ~ReportViewer();

    void loadReport(const QString &reportPath);
    void reloadReport();

private slots:
    void onOpenReport();
    void onReloadReport();
    void onBack();
    void onForward();
    void onUrlChanged(const QUrl &url);
    void onLoadStarted();
    void onLoadFinished(bool ok);

private:
    // UI components
    QVBoxLayout *mainLayout;
    QHBoxLayout *toolbarLayout;
#if SCSP_USE_WEBENGINE
    QWebEngineView *webView;
#else
    QTextBrowser *webView;
#endif
    QPushButton *openButton;
    QPushButton *reloadButton;
    QPushButton *backButton;
    QPushButton *forwardButton;
    QLineEdit *urlEdit;
    QProgressBar *progressBar;

    // Report path
    QString currentReportPath;
};

} // namespace scsp::gui
