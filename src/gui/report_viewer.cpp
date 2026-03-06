#include "report_viewer.h"
#include <QFileInfo>
#include <QUrl>

namespace scsp::gui {

ReportViewer::ReportViewer(QWidget *parent) : QWidget(parent) {
    mainLayout = new QVBoxLayout(this);
    toolbarLayout = new QHBoxLayout();

    openButton = new QPushButton("Open");
    reloadButton = new QPushButton("Reload");
    backButton = new QPushButton("Back");
    forwardButton = new QPushButton("Forward");

    urlEdit = new QLineEdit();
    urlEdit->setReadOnly(true);

    progressBar = new QProgressBar();
    progressBar->setMaximumWidth(100);
    progressBar->setMinimum(0);
    progressBar->setMaximum(100);
    progressBar->setValue(0);

    toolbarLayout->addWidget(openButton);
    toolbarLayout->addWidget(reloadButton);
    toolbarLayout->addWidget(backButton);
    toolbarLayout->addWidget(forwardButton);
    toolbarLayout->addWidget(urlEdit);
    toolbarLayout->addWidget(progressBar);

#if SCSP_USE_WEBENGINE
    webView = new QWebEngineView();
#else
    webView = new QTextBrowser();
    webView->setOpenExternalLinks(true);
    progressBar->hide();
#endif

    mainLayout->addLayout(toolbarLayout);
    mainLayout->addWidget(webView);

    connect(openButton, &QPushButton::clicked, this, &ReportViewer::onOpenReport);
    connect(reloadButton, &QPushButton::clicked, this, &ReportViewer::onReloadReport);
#if SCSP_USE_WEBENGINE
    connect(backButton, &QPushButton::clicked, webView, &QWebEngineView::back);
    connect(forwardButton, &QPushButton::clicked, webView, &QWebEngineView::forward);
    connect(webView, &QWebEngineView::urlChanged, this, &ReportViewer::onUrlChanged);
    connect(webView, &QWebEngineView::loadStarted, this, &ReportViewer::onLoadStarted);
    connect(webView, &QWebEngineView::loadFinished, this, &ReportViewer::onLoadFinished);
    connect(webView, &QWebEngineView::loadProgress, progressBar, &QProgressBar::setValue);
#else
    connect(backButton, &QPushButton::clicked, webView, &QTextBrowser::backward);
    connect(forwardButton, &QPushButton::clicked, webView, &QTextBrowser::forward);
#endif

    setLayout(mainLayout);
}

ReportViewer::~ReportViewer() {
}

void ReportViewer::loadReport(const QString &reportPath) {
    QFileInfo fileInfo(reportPath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        return;
    }

    currentReportPath = reportPath;
    QUrl url = QUrl::fromLocalFile(reportPath);
#if SCSP_USE_WEBENGINE
    webView->load(url);
#else
    webView->setSource(url);
    urlEdit->setText(url.toString());
#endif
}

void ReportViewer::reloadReport() {
    if (!currentReportPath.isEmpty()) {
        loadReport(currentReportPath);
    }
}

void ReportViewer::onOpenReport() {
    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Open Report",
        "",
        "HTML Files (*.html);;All Files (*.*)");
    if (!fileName.isEmpty()) {
        loadReport(fileName);
    }
}

void ReportViewer::onReloadReport() {
    reloadReport();
}

void ReportViewer::onBack() {
#if SCSP_USE_WEBENGINE
    webView->back();
#else
    webView->backward();
#endif
}

void ReportViewer::onForward() {
#if SCSP_USE_WEBENGINE
    webView->forward();
#else
    webView->forward();
#endif
}

void ReportViewer::onUrlChanged(const QUrl &url) {
    urlEdit->setText(url.toString());
}

void ReportViewer::onLoadStarted() {
#if SCSP_USE_WEBENGINE
    progressBar->show();
#else
    progressBar->hide();
#endif
}

void ReportViewer::onLoadFinished(bool ok) {
#if SCSP_USE_WEBENGINE
    progressBar->hide();
    if (!ok) {
        webView->setHtml("<html><body><h1>Error</h1><p>Failed to load report.</p></body></html>");
    }
#else
    Q_UNUSED(ok);
#endif
}

} // namespace scsp::gui
