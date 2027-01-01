#pragma once

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>
#include <QString>

class RoomEngine;

class CSAPIServer : public QObject
{
    Q_OBJECT

public:
    explicit CSAPIServer(RoomEngine *engine, quint16 port = 2244, QObject *parent = nullptr);
    ~CSAPIServer() override;

    bool start();
    void stop();

    void broadcast(const QString &line);

private slots:
    void onNewConnection();
    void onClientDisconnected();
    void onClientReadyRead();

private:
    void processCommandLine(QTcpSocket *socket, const QString &line);

    RoomEngine *m_engine = nullptr;
    QTcpServer *m_server = nullptr;
    quint16 m_port;
    QList<QTcpSocket*> m_clients;
};
