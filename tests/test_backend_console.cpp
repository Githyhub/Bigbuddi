#include "BackendConsole.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QFileInfo>
#include <QQmlContext>
#include <QQuickView>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/stat.h>

static const int originalError = ::dup(STDERR_FILENO);
static void check(bool condition, const char *message)
{
    if (!condition) { ::dprintf(originalError, "CONSOLE TEST FAILED: %s\n", message); std::exit(1); }
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir directory;
    check(directory.isValid(), "temporary directory");
    {
        BackendConsole console(directory.filePath("console.log"));
        check(console.capturing(), "capture setup");
        std::printf("stdout probe\n");
        std::fprintf(stderr, "stderr probe\n");
        std::fprintf(stderr, "client_secret=FAKE_SECRET passcode=FAKE_CODE Authorization: Bearer FAKE_ACCESS\n");
        std::fprintf(stderr, "eyJhbGciOiJIUzI1NiJ9.eyJ0ZXN0IjoxfQ.c2lnbmF0dXJl\n");
        console.drain();
        console.copyAll();
        QString copied = app.clipboard()->text();
        check(copied.contains("stdout probe") && copied.contains("stderr probe"), "both native output streams");
        check(!copied.contains("FAKE_SECRET") && !copied.contains("FAKE_CODE") && !copied.contains("FAKE_ACCESS"), "credential redaction");
        check(!copied.contains("eyJhbGci"), "JWT redaction");
        check(copied.contains("REDACTED"), "visible redaction markers");
        const QByteArray utf8 = QString::fromUtf8("UTF8 ✓").toUtf8();
        check(::write(STDOUT_FILENO, utf8.constData(), utf8.size() - 1) == utf8.size() - 1, "UTF8 first write");
        console.drain();
        check(::write(STDOUT_FILENO, utf8.constData() + utf8.size() - 1, 1) == 1, "UTF8 second write");
        check(::write(STDOUT_FILENO, "\n", 1) == 1, "newline write");
        console.drain();
        console.copyAll();
        check(app.clipboard()->text().contains(QString::fromUtf8("UTF8 ✓")), "split UTF8 output");
        for (int index = 0; index < 2300; ++index) std::printf("bounded row %d\n", index);
        console.drain();
        check(console.rowCount() == 2000, "bounded retained rows");
        QQuickView view;
        view.rootContext()->setContextProperty("backendConsole", &console);
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.setSource(QUrl("qrc:/BackendConsole.qml"));
        check(view.status() == QQuickView::Ready, "console QML loads");
        view.resize(960, 600);
        view.show();
        app.processEvents();
        check(view.errors().isEmpty(), "console QML has no errors");
        bool reopened = false;
        QObject::connect(&console, &BackendConsole::showRequested, [&]() { reopened = true; });
        console.showWindow();
        check(reopened, "reopen signal");
        console.clear();
        check(console.rowCount() == 0, "clear view");
        check(QFileInfo::exists(console.logPath()), "clear preserves log file");
        struct stat info {};
        check(::stat(QFile::encodeName(console.logPath()).constData(), &info) == 0
            && (info.st_mode & 0777) == 0600, "private file permissions");
    }
    std::printf("BACKEND_CONSOLE_TESTS_PASSED\n");
    return 0;
}
