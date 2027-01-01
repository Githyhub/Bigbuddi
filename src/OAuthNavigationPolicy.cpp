#include "OAuthNavigationPolicy.h"
#include <QUrlQuery>

bool OAuthNavigationPolicy::isZoomAuthorizationUrl(const QUrl &url)
{
    return url.isValid() && url.scheme() == "https" && url.userInfo().isEmpty()
        && (url.host() == "zoom.us" || url.host() == "zoomgov.com")
        && url.port(443) == 443 && url.path() == "/oauth/authorize" && !url.hasFragment();
}

bool OAuthNavigationPolicy::configure(const QUrl &url)
{
    m_authorizationUrl = QUrl();
    m_redirectUri = QUrl();
    m_state.clear();
    if (!isZoomAuthorizationUrl(url)) return false;
    const QUrlQuery query(url);
    for (const auto *name : {"response_type", "client_id", "redirect_uri", "state", "code_challenge", "code_challenge_method"}) {
        if (query.allQueryItemValues(QString::fromLatin1(name), QUrl::FullyDecoded).size() != 1
            || query.queryItemValue(QString::fromLatin1(name), QUrl::FullyDecoded).isEmpty()) return false;
    }
    if (query.queryItemValue("response_type") != "code"
        || query.queryItemValue("code_challenge_method") != "S256") return false;
    const QUrl redirect(query.queryItemValue("redirect_uri", QUrl::FullyDecoded));
    if (!redirect.isValid() || redirect.scheme() != "http" || redirect.host() != "127.0.0.1"
        || redirect.port() <= 0 || redirect.userInfo().size() || redirect.path() != "/callback"
        || redirect.hasQuery() || redirect.hasFragment()) return false;
    m_redirectUri = redirect;
    m_state = query.queryItemValue("state", QUrl::FullyDecoded);
    m_authorizationUrl = url;
    return true;
}

bool OAuthNavigationPolicy::isCallback(const QUrl &url) const
{
    if (m_state.isEmpty() || !url.isValid() || url.scheme() != m_redirectUri.scheme()
        || url.host() != m_redirectUri.host() || url.port() != m_redirectUri.port()
        || url.path() != m_redirectUri.path() || !url.userInfo().isEmpty() || url.hasFragment()) return false;
    const QUrlQuery query(url);
    return query.allQueryItemValues("state", QUrl::FullyDecoded).size() == 1
        && query.queryItemValue("state", QUrl::FullyDecoded) == m_state
        && (query.hasQueryItem("code") || query.hasQueryItem("error"));
}

bool OAuthNavigationPolicy::allows(const QUrl &url) const
{
    if (m_authorizationUrl.isEmpty() || !url.isValid()) return false;
    if (url == QUrl("about:blank")) return true;
    // HTTPS permits normal Zoom, CAPTCHA, and identity-provider redirects.
    // Only the exact, state-bound PKCE redirect may use loopback HTTP.
    return (url.scheme() == "https" && !url.host().isEmpty() && url.userInfo().isEmpty())
        || isCallback(url);
}
