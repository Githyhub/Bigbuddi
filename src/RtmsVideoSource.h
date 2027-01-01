#pragma once
#include <QObject>
#include <QImage>
#include <QTimer>
#include <memory>

struct RtmsSessionConfig {
    QByteArray meetingUuid, streamId, signature, serverUrl, caFile;
    QString meetingNumber;
    bool jpeg = false;
    static bool load(const QString &path, RtmsSessionConfig &result, QString &error,
                     const QString &expectedMeetingNumber = {});
};

class RtmsWorker;
class RtmsVideoSource final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY changed)
    Q_PROPERTY(quint64 frameRevision READ frameRevision NOTIFY changed)
public:
    explicit RtmsVideoSource(QObject *parent = nullptr);
    ~RtmsVideoSource() override;
    QString status() const { return m_status; }
    bool hasFrame() const { return m_hasFrame; }
    quint64 frameRevision() const { return m_revision; }
    bool start(const QString &file, const QString &expectedMeetingNumber = {});
    Q_INVOKABLE void stop();
    Q_INVOKABLE void reconnect() { start(m_sessionFile, m_expectedMeetingNumber); }
    static bool sdkSmokeTest(QString &error);
signals:
    void changed();
    void frameReady(const QImage &image);
    void frameCleared();
private:
    void setStatus(const QString &status);
    QString m_status = QStringLiteral("RTMS is stopped.");
    bool m_hasFrame = false;
    quint64 m_revision = 0;
    quint64 m_generation = 0;
    QString m_sessionFile, m_expectedMeetingNumber;
    QTimer m_deliveryTimer;
    std::unique_ptr<RtmsWorker> m_worker;
};
