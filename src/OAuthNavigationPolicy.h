#pragma once
#include <QUrl>
#include <QString>

class OAuthNavigationPolicy final
{
public:
    static bool isZoomAuthorizationUrl(const QUrl &url);
    bool configure(const QUrl &authorizationUrl);
    bool allows(const QUrl &url) const;
    bool isCallback(const QUrl &url) const;
    QUrl authorizationUrl() const { return m_authorizationUrl; }
private:
    QUrl m_authorizationUrl, m_redirectUri;
    QString m_state;
};
