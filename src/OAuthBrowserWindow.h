#pragma once
#include "OAuthNavigationPolicy.h"
#include <QMainWindow>

class QWebEngineProfile;
class QWebEngineView;
class QWebEnginePage;
class QLabel;

class OAuthBrowserWindow final : public QMainWindow
{
    Q_OBJECT
public:
    OAuthBrowserWindow(QWebEngineProfile *profile, const OAuthNavigationPolicy &policy);
    void start();
    QWebEngineView *view() const { return m_view; }
    bool callbackCompleted() const { return m_callbackCompleted; }
signals:
    void callbackReceived();
private:
    QWebEnginePage *createPage(QWebEngineView *view, QLabel *origin);
    QWebEnginePage *createPopup();
    QWebEngineProfile *m_profile;
    OAuthNavigationPolicy m_policy;
    QWebEngineView *m_view;
    QLabel *m_origin;
    bool m_callbackCompleted = false;
};
