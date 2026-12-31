#include "EmbeddedBrowserEnvironment.h"
#include <QCoreApplication>
#include <QProcess>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 2) return 2;
    // Use the same clean/Jetson-compatible environment as the actual helper.
    QProcess process;
    process.setProcessEnvironment(EmbeddedBrowserEnvironment::authorization());
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start(QString::fromLocal8Bit(argv[1]), QStringList());
    if (!process.waitForStarted(3000) || !process.waitForFinished(20000)) return 2;
    return process.exitStatus() == QProcess::NormalExit ? process.exitCode() : 2;
}
