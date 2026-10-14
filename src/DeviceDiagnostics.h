#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

// Local hardware diagnostics only. Never calls or configures the Meeting SDK.
class DeviceDiagnostics final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList missingPackages READ missingPackages NOTIFY supportChanged)
    Q_PROPERTY(QString supportStatus READ supportStatus NOTIFY supportChanged)
    Q_PROPERTY(QString driverStatus READ driverStatus NOTIFY supportChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY supportChanged)
    Q_PROPERTY(bool installing READ installing NOTIFY supportChanged)
    Q_PROPERTY(bool canInstall READ canInstall NOTIFY supportChanged)
    Q_PROPERTY(bool cameraSupportReady READ cameraSupportReady NOTIFY supportChanged)
    Q_PROPERTY(bool micSupportReady READ micSupportReady NOTIFY supportChanged)
    Q_PROPERTY(bool cheeseReady READ cheeseReady NOTIFY supportChanged)
    Q_PROPERTY(bool pavucontrolReady READ pavucontrolReady NOTIFY supportChanged)
    Q_PROPERTY(QString toolStatus READ toolStatus NOTIFY supportChanged)
    Q_PROPERTY(QVariantList microphones READ microphones NOTIFY microphonesChanged)
    Q_PROPERTY(bool micRunning READ micRunning NOTIFY micChanged)
    Q_PROPERTY(int micLevel READ micLevel NOTIFY micChanged)
    Q_PROPERTY(double micDb READ micDb NOTIFY micChanged)
    Q_PROPERTY(bool micClipping READ micClipping NOTIFY micChanged)
    Q_PROPERTY(QString micStatus READ micStatus NOTIFY micChanged)
    Q_PROPERTY(bool meetingActive READ meetingActive NOTIFY meetingActiveChanged)
public:
    explicit DeviceDiagnostics(QObject *parent = nullptr);
    ~DeviceDiagnostics() override;
    QStringList missingPackages() const { return m_missing; }
    QString supportStatus() const { return m_supportStatus; }
    QString driverStatus() const { return m_driverStatus; }
    bool checking() const { return m_checking; }
    bool installing() const { return m_installing; }
    bool canInstall() const;
    bool cameraSupportReady() const;
    bool micSupportReady() const;
    bool cheeseReady() const;
    bool pavucontrolReady() const;
    QString toolStatus() const { return m_toolStatus; }
    QVariantList microphones() const { return m_microphones; }
    bool micRunning() const { return m_micRunning; }
    int micLevel() const { return m_level; }
    double micDb() const { return m_db; }
    bool micClipping() const { return m_clipping; }
    QString micStatus() const { return m_micStatus; }
    bool meetingActive() const { return m_meetingActive; }
    void setMeetingActive(bool active);
    Q_INVOKABLE void refreshSupport();
    Q_INVOKABLE void installSupport();
    Q_INVOKABLE void startMicTest(int index);
    Q_INVOKABLE void stopMicTest();
    Q_INVOKABLE bool openCameraTest();
    Q_INVOKABLE bool openAudioSettings();

    // Pure parsing/meter helpers are also used by hardware-free unit tests.
    static QStringList requiredPackages();
    static QStringList missingSupportPackages(const QByteArray &output);
    static QByteArray installerScript(const QStringList &packages);
    static QStringList terminalArguments(const QString &program, const QString &script,
                                         const QString &directory);
    static QVariantList parsePulseSources(const QByteArray &output);
    static QVariantList parseAlsaCapture(const QByteArray &output);
    static double pcmDb(const QByteArray &pcm, bool *clipping = nullptr);
signals:
    void supportChanged();
    void microphonesChanged();
    void micChanged();
    void meetingActiveChanged();
    void installSuggested();
private:
    void refreshMicrophones();
    void finishProbe();
    QString terminalProgram() const;
    void pollInstaller();
    void installFinished(int code);
    void readMic();
    bool launchTool(const QString &program, const QString &label);
    QProcessEnvironment utilityEnvironment() const;
    QProcess m_probe, m_capture;
    QTimer m_meter, m_testLimit, m_noData, m_installPoll;
    QString m_installDirectory;
    QByteArray m_installLogTail;
    qint64 m_installPid = 0, m_installLogOffset = 0;
    int m_installPolls = 0;
    QStringList m_missing;
    QString m_supportStatus = QStringLiteral("Checking camera and microphone support…");
    QString m_driverStatus;
    QString m_toolStatus;
    QString m_lastInstallError;
    QString m_micStatus = QStringLiteral("Microphone is off. Start a local test to see the input level.");
    QVariantList m_microphones;
    QByteArray m_tail, m_error;
    bool m_checking = false, m_installing = false, m_prompted = false;
    bool m_cameraReady = false, m_meetingActive = false;
    bool m_micRunning = false, m_clipping = false, m_captureRequested = false;
    int m_probePhase = 0, m_level = 0;
    double m_db = -60, m_power = 0;
    qint64 m_samples = 0;
    quint64 m_probeGeneration = 0;
};
