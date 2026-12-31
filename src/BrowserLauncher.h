#pragma once
#include <QObject>
#include <QUrl>
#ifdef USE_WEB_MEETING_GALLERY
#include <QPointer>
#include <QProcess>
class QJsonObject;
#endif

class BrowserLauncher : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    ~BrowserLauncher() override;
    Q_INVOKABLE bool openUrl(const QUrl &url) { return launch(url); }
    static bool launch(const QUrl &url);
    static BrowserLauncher *instance();
    void closeAuthorization();
#ifdef USE_WEB_MEETING_GALLERY
    bool openWebMeeting(const QJsonObject &session);
    void closeWebMeeting();
#endif
signals:
    void authorizationCancelled();
    void authorizationFailed(const QString &message);
#ifdef USE_WEB_MEETING_GALLERY
private:
    QPointer<QProcess> m_webMeeting;
#endif
};
