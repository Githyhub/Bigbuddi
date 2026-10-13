/**
 * CSAPIServer.cpp
 *
 * Crestron / Extron / AMX / Q-SYS Automation Server for OpenRoom.
 *
 * What is ZR-CSAPI?
 * The Zoom Rooms Command Line / Control System API (ZR-CSAPI) is the industry standard
 * ASCII TCP protocol (listening on port 2244) used by commercial AV processors
 * to monitor and control conference rooms.
 *
 * Supported workflows:
 * - Status Broadcasts: Whenever call status, mute state, or camera state changes,
 *   a line such as `*s Call Status: InMeeting` is broadcast to all connected touchpanels.
 * - Command Execution: Commands like `zCommand Dial Start: <id>`, `zCommand Audio Mute: on`,
 *   and `zCommand Call Disconnect` are parsed, validated, and relayed to RoomEngine.
 *
 * AV Integrator Tip:
 * You can test this live with telnet or netcat:
 *   nc <jetson-ip> 2244
 *   zStatus Call
 */

#include "CSAPIServer.h"
#include "RoomEngine.h"
#include <QDebug>

CSAPIServer::CSAPIServer(RoomEngine *engine, quint16 port, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_port(port)
{
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &CSAPIServer::onNewConnection);
    connect(m_engine, &RoomEngine::inMeetingChanged, this, [this]() {
        broadcast(QString("*s Call Status: %1").arg(m_engine->inMeeting() ? "InMeeting" : "Idle"));
    });
    connect(m_engine, &RoomEngine::audioMutedChanged, this, [this]() {
        broadcast(QString("*s Audio Mute: %1").arg(m_engine->audioMuted() ? "on" : "off"));
    });
    connect(m_engine, &RoomEngine::videoMutedChanged, this, [this]() {
        broadcast(QString("*s Video Mute: %1").arg(m_engine->videoMuted() ? "on" : "off"));
    });
}

CSAPIServer::~CSAPIServer()
{
    stop();
}

bool CSAPIServer::start()
{
    if (!m_server->listen(QHostAddress::Any, m_port)) {
        qWarning() << "[ZR-CSAPI Native] Failed to bind TCP port" << m_port << ":" << m_server->errorString();
        return false;
    }
    qInfo() << "[ZR-CSAPI Native] Crestron/Extron CLI listening on TCP port" << m_port;
    return true;
}

void CSAPIServer::stop()
{
    for (auto *socket : m_clients) {
        socket->disconnectFromHost();
    }
    m_clients.clear();
    if (m_server->isListening()) {
        m_server->close();
    }
}

void CSAPIServer::broadcast(const QString &line)
{
    QByteArray data = line.toUtf8();
    if (!data.endsWith("\r\n")) {
        data.append("\r\n");
    }
    for (auto *client : m_clients) {
        if (client->state() == QAbstractSocket::ConnectedState) {
            client->write(data);
            client->flush();
        }
    }
}

void CSAPIServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        m_clients.append(socket);

        qInfo() << "[ZR-CSAPI Native] AV processor connected from" << socket->peerAddress().toString();

        connect(socket, &QTcpSocket::readyRead, this, &CSAPIServer::onClientReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &CSAPIServer::onClientDisconnected);

        // Send initial status banner
        QString status = m_engine->inMeeting() ? "InMeeting" : "Idle";
        socket->write(QString("*s Call Status: %1\r\n").arg(status).toUtf8());
        socket->write(QString("*s Audio Mute: %1\r\n").arg(m_engine->audioMuted() ? "on" : "off").toUtf8());
        socket->write(QString("*s Video Mute: %1\r\n").arg(m_engine->videoMuted() ? "on" : "off").toUtf8());
        socket->flush();
    }
}

void CSAPIServer::onClientDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket*>(sender());
    if (socket) {
        qInfo() << "[ZR-CSAPI Native] AV processor disconnected:" << socket->peerAddress().toString();
        m_clients.removeAll(socket);
        socket->deleteLater();
    }
}

void CSAPIServer::onClientReadyRead()
{
    auto *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    while (socket->canReadLine()) {
        QByteArray lineBytes = socket->readLine();
        QString line = QString::fromUtf8(lineBytes).trimmed();
        if (!line.isEmpty()) {
            processCommandLine(socket, line);
        }
    }
}

void CSAPIServer::processCommandLine(QTcpSocket *socket, const QString &line)
{
    QString logLine = line;
    if (line.startsWith(QStringLiteral("zCommand Dial Start:"), Qt::CaseInsensitive)) {
        logLine = QStringLiteral("zCommand Dial Start: <meeting and passcode redacted>");
    }
    qInfo() << "[ZR-CSAPI Command]" << logLine;

    if (line.compare("zStatus Call", Qt::CaseInsensitive) == 0) {
        QString status = m_engine->inMeeting() ? "InMeeting" : "Idle";
        socket->write(QString("*s Call Status: %1\r\n").arg(status).toUtf8());
    }
    else if (line.compare("zStatus Audio", Qt::CaseInsensitive) == 0) {
        socket->write(QString("*s Audio Mute: %1\r\n").arg(m_engine->audioMuted() ? "on" : "off").toUtf8());
    }
    else if (line.compare("zStatus Video", Qt::CaseInsensitive) == 0) {
        socket->write(QString("*s Video Mute: %1\r\n").arg(m_engine->videoMuted() ? "on" : "off").toUtf8());
    }
    else if (line.startsWith("zCommand Dial Start:", Qt::CaseInsensitive)) {
        const QString prefix = QStringLiteral("zCommand Dial Start:");
        QString after = line.mid(prefix.length()).trimmed();
        QString meetingId = after.section(' ', 0, 0);
        QString passcode = after.section(' ', 1, 1);
        const bool accepted = m_engine->joinMeeting(meetingId, passcode);
        socket->write(accepted ? "*r DialResult: Success\r\n" : "*e DialResult: Failed\r\n");
    }
    else if (line.compare("zCommand Call Disconnect", Qt::CaseInsensitive) == 0) {
        const bool accepted = m_engine->leaveMeeting();
        socket->write(accepted ? "*r CallDisconnect: Success\r\n" : "*e CallDisconnect: Failed\r\n");
    }
    else if (line.startsWith("zCommand Audio Mute:", Qt::CaseInsensitive)) {
        const QString prefix = QStringLiteral("zCommand Audio Mute:");
        QString state = line.mid(prefix.length()).trimmed().toLower();
        bool accepted = true;
        if (state == "on") {
            if (!m_engine->audioMuted()) accepted = m_engine->toggleAudio();
        } else if (state == "off") {
            if (m_engine->audioMuted()) accepted = m_engine->toggleAudio();
        } else {
            accepted = m_engine->toggleAudio();
        }
        if (accepted) {
            QString res = m_engine->audioMuted() ? "on" : "off";
            socket->write(QString("*r AudioMute: %1\r\n").arg(res).toUtf8());
        } else {
            socket->write("*e AudioMute: Failed\r\n");
        }
    }
    else if (line.startsWith("zCommand Video Mute:", Qt::CaseInsensitive)) {
        const QString prefix = QStringLiteral("zCommand Video Mute:");
        QString state = line.mid(prefix.length()).trimmed().toLower();
        bool accepted = true;
        if (state == "on") {
            if (!m_engine->videoMuted()) accepted = m_engine->toggleVideo();
        } else if (state == "off") {
            if (m_engine->videoMuted()) accepted = m_engine->toggleVideo();
        } else {
            accepted = m_engine->toggleVideo();
        }
        if (accepted) {
            QString res = m_engine->videoMuted() ? "on" : "off";
            socket->write(QString("*r VideoMute: %1\r\n").arg(res).toUtf8());
        } else {
            socket->write("*e VideoMute: Failed\r\n");
        }
    }
    else if (line.startsWith("zCommand Layout Set:", Qt::CaseInsensitive)) {
        const QString prefix = QStringLiteral("zCommand Layout Set:");
        QString mode = line.mid(prefix.length()).trimmed().toLower();
        m_engine->setLayoutMode(mode);
        socket->write(QString("*r LayoutSet: %1\r\n").arg(mode).toUtf8());
    }
    else if (line.startsWith("zCommand Camera PTZ:", Qt::CaseInsensitive)) {
        const QString prefix = QStringLiteral("zCommand Camera PTZ:");
        QString cmd = line.mid(prefix.length()).trimmed();
        m_engine->triggerPTZ(cmd);
        socket->write(QString("*r CameraPTZ: %1\r\n").arg(cmd).toUtf8());
    }
    else {
        socket->write("*e Unknown Command\r\n");
    }
    socket->flush();
}
