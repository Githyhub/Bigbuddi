#include "PublicOAuthConfig.h"
#include "OpenRoomBuildConfig.h"
#include <QSettings>

QString PublicOAuthConfig::defaultClientId()
{
    return QString::fromLatin1(OPENROOM_DEFAULT_PUBLIC_OAUTH_CLIENT_ID);
}

QString PublicOAuthConfig::clientId(const QSettings &settings)
{
    const auto saved = settings.value(QStringLiteral("oauth/clientId")).toString().trimmed();
    if (!saved.isEmpty()) return saved;
    return settings.value(QStringLiteral("oauth/defaultClientDisabled"), false).toBool()
        ? QString() : defaultClientId();
}

bool PublicOAuthConfig::mayLoadRefreshToken(const QSettings &settings, const QString &clientId)
{
    if (clientId.isEmpty()) return false;
    const auto binding = settings.value(QStringLiteral("oauth/refreshTokenClientId")).toString();
    if (settings.contains(QStringLiteral("oauth/refreshTokenClientId"))) return binding == clientId;
    // Preserve existing explicit configurations; don't adopt an old token for a new bundled ID.
    return settings.value(QStringLiteral("oauth/clientId")).toString().trimmed() == clientId;
}
