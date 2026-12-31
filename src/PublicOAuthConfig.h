#pragma once
#include <QString>
class QSettings;

namespace PublicOAuthConfig {
QString defaultClientId();
QString clientId(const QSettings &settings);
bool mayLoadRefreshToken(const QSettings &settings, const QString &clientId);
}
