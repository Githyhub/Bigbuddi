#include "OAuthBrowserWindow.h"
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <functional>

namespace {
class AuthorizationPage final : public QWebEnginePage
{
public:
    AuthorizationPage(QWebEngineProfile *profile, const OAuthNavigationPolicy &policy, QObject *parent)
        : QWebEnginePage(profile, parent), policy(policy) {}
    std::function<QWebEnginePage *()> popup;
    std::function<void()> blocked;
protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool) override {
        if (policy.allows(url)) return true;
        if (blocked) blocked();
        return false;
    }
    QWebEnginePage *createWindow(WebWindowType) override { return popup ? popup() : nullptr; }
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &, int, const QString &) override {
        // A sign-in page can print credentials/URLs; never forward its console to app logs.
    }
private:
    OAuthNavigationPolicy policy;
};
}

OAuthBrowserWindow::OAuthBrowserWindow(QWebEngineProfile *profile, const OAuthNavigationPolicy &policy)
    : m_profile(profile), m_policy(policy), m_view(new QWebEngineView(this)), m_origin(new QLabel(this))
{
    setWindowTitle(QStringLiteral("Bigbuddi — Authorize with Zoom"));
    resize(1000, 760);
    setMinimumSize(620, 480);
    auto *toolbar = addToolBar(QStringLiteral("Zoom sign-in"));
    toolbar->setMovable(false);
    auto *back = toolbar->addAction(QStringLiteral("Back"));
    auto *reload = toolbar->addAction(QStringLiteral("Reload"));
    m_origin->setText(QStringLiteral("https://zoom.us"));
    m_origin->setMargin(10);
    m_origin->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_origin->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(m_origin);
    auto *cancel = toolbar->addAction(QStringLiteral("Cancel"));
    connect(back, &QAction::triggered, m_view, &QWebEngineView::back);
    connect(reload, &QAction::triggered, m_view, &QWebEngineView::reload);
    connect(cancel, &QAction::triggered, this, &QWidget::close);
    setCentralWidget(m_view);
    m_view->setPage(createPage(m_view, m_origin));
    connect(profile, &QWebEngineProfile::downloadRequested, this,
        [](QWebEngineDownloadRequest *request) { request->cancel(); });
}

void OAuthBrowserWindow::start() { m_view->setUrl(m_policy.authorizationUrl()); }

QWebEnginePage *OAuthBrowserWindow::createPage(QWebEngineView *view, QLabel *origin)
{
    auto *page = new AuthorizationPage(m_profile, m_policy, view);
    view->setContextMenuPolicy(Qt::NoContextMenu);
    page->settings()->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, false);
    page->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, false);
    page->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
    page->popup = [this]() { return createPopup(); };
    page->blocked = [origin]() { origin->setText(QStringLiteral("This sign-in navigation was blocked.")); };
    connect(page, &QWebEnginePage::certificateError, this, [origin](QWebEngineCertificateError error) {
        error.rejectCertificate();
        origin->setText(QStringLiteral("The sign-in server certificate could not be verified."));
    });
    connect(page, &QWebEnginePage::featurePermissionRequested, this,
        [page](const QUrl &url, QWebEnginePage::Feature feature) {
            page->setFeaturePermission(url, feature, QWebEnginePage::PermissionDeniedByUser);
        });
    connect(page, &QWebEnginePage::urlChanged, this, [this, origin](const QUrl &url) {
        origin->setText(m_policy.isCallback(url) ? QStringLiteral("Completing Zoom authorization…")
                                               : url.scheme() + QStringLiteral("://") + url.host());
    });
    connect(page, &QWebEnginePage::loadFinished, this, [this, page, origin](bool ok) {
        if (ok && m_policy.isCallback(page->url())) {
            m_callbackCompleted = true;
            emit callbackReceived();
            close();
        } else if (!ok) {
            origin->setText(QStringLiteral("Could not load sign-in. Check connectivity or try Reload."));
        }
    });
    return page;
}

QWebEnginePage *OAuthBrowserWindow::createPopup()
{
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QStringLiteral("Zoom sign-in"));
    dialog->resize(800, 680);
    auto *layout = new QVBoxLayout(dialog);
    auto *origin = new QLabel(QStringLiteral("Opening sign-in…"), dialog);
    auto *view = new QWebEngineView(dialog);
    auto *page = createPage(view, origin);
    view->setPage(page);
    layout->addWidget(origin);
    layout->addWidget(view);
    connect(page, &QWebEnginePage::windowCloseRequested, dialog, &QDialog::close);
    dialog->show();
    return page;
}
