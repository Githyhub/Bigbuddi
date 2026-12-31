#pragma once
#include <QObject>
#include <QUrl>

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
signals:
    void authorizationCancelled();
    void authorizationFailed(const QString &message);
};
