#include <QGuiApplication>
#include <QQuickView>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickImageProvider>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QEventLoop>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include "../src/MeetingVideoProvider.h"

static QStringList warnings;
static void messages(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        warnings.append(message);
    fprintf(stderr, "%s\n", qPrintable(message));
}
static void check(bool ok, const char *label)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", label); std::exit(1); }
}
static void settle()
{
    QEventLoop loop;
    QTimer::singleShot(180, &loop, &QEventLoop::quit);
    loop.exec();
}
static QQuickItem *findVisual(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name) return item;
    for (auto *child : item->childItems())
        if (auto *found = findVisual(child, name)) return found;
    return nullptr;
}
static bool savePreview(QQuickView &view, const QString &path)
{
    const QImage window = view.grabWindow();
    if (!window.isNull()) return window.save(path);
    auto grab = view.rootObject()->grabToImage();
    if (grab) {
        QEventLoop loop;
        QObject::connect(grab.get(), &QQuickItemGrabResult::ready, &loop, &QEventLoop::quit);
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        loop.exec();
        if (!grab->image().isNull()) return grab->image().save(path);
    }
    // Some offscreen Qt builds cannot read back a software surface. The smoke
    // assertions still run; requested previews must never silently succeed.
    if (!qEnvironmentVariableIsSet("OPENROOM_UI_SCREENSHOTS")) {
        fprintf(stderr, "NOTE: offscreen image readback unavailable; preview skipped.\n");
        return true;
    }
    return false;
}
static MeetingVideoProvider *videoFixture()
{
    auto *provider = new MeetingVideoProvider;
    QImage frame(640, 360, QImage::Format_RGB32);
    frame.fill(QColor("#204276"));
    provider->updateFrame(1, frame);
    provider->updateFrame(3, frame);
    check(provider->requestImage("1?frame=42", nullptr, {}).pixelColor(0, 0) == QColor("#204276"),
          "production video provider serves received frames with QML cache key");
    return provider;
}
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    qInstallMessageHandler(messages);
    QQuickView controller;
    controller.engine()->addImageProvider("meetingvideo", videoFixture());
    QQmlComponent fixture(controller.engine(), QUrl("qrc:/tests/MockRoom.qml"));
    std::unique_ptr<QObject> room(fixture.create());
    check(bool(room), "room fixture loads");
    QQmlComponent consoleFixture(controller.engine());
    consoleFixture.setData("import QtQuick; QtObject { property int opened: 0; function showWindow() { opened++ } }", QUrl());
    std::unique_ptr<QObject> console(consoleFixture.create());
    check(bool(console), "console fixture loads");
    QQmlComponent deviceFixture(controller.engine(), QUrl("qrc:/tests/MockDeviceDiagnostics.qml"));
    std::unique_ptr<QObject> devices(deviceFixture.create());
    check(bool(devices), "device diagnostics fixture loads");
    controller.rootContext()->setContextProperty("room", room.get());
    controller.rootContext()->setContextProperty("backendConsole", console.get());
    controller.rootContext()->setContextProperty("deviceDiagnostics", devices.get());
    controller.setResizeMode(QQuickView::SizeRootObjectToView);
    controller.resize(800, 850);
    controller.setSource(QUrl("qrc:/MainController.qml"));
    check(controller.status() == QQuickView::Ready, "controller loads");
    controller.show();
    settle();
    auto find = [&](const char *name) {
        QObject *item = controller.rootObject()->findChild<QObject *>(name);
        if (!item) item = findVisual(controller.rootObject(), QString::fromUtf8(name));
        if (!item) item = findVisual(controller.contentItem(), QString::fromUtf8(name));
        check(item != nullptr, name);
        return item;
    };
    auto openMenu = [&]() {
        check(QMetaObject::invokeMethod(find("settingsGearButton"), "clicked"), "settings gear click");
        settle();
        check(find("roomSettingsMenu")->property("visible").toBool(), "settings gear opens room controls");
    };
    QObject *meeting = find("meetingInput");
    QObject *passcode = find("passcodeInput");
    QObject *key7 = find("key7");
    QObject *join = find("joinButton");
    meeting->setProperty("text", "12345678901");
    check(meeting->property("text").toString() == "123 4567 8901", "3 4 4 meeting format");
    passcode->setProperty("text", "Ab*7");
    qobject_cast<QQuickItem *>(passcode)->forceActiveFocus();
    settle();
    check(key7->property("focusPolicy").toInt() == 0, "keypad cannot steal focus");
    check(QMetaObject::invokeMethod(key7, "clicked"), "keypad click");
    check(meeting->property("text").toString() == "123 4567 8901", "passcode keypad leaves meeting unchanged");
    check(passcode->property("text").toString() == "Ab*77", "passcode receives keypad digit");
    const QString expectedPasscode = passcode->property("text").toString();
    check(QMetaObject::invokeMethod(join, "clicked"), "join click");
    check(room->property("joinedId").toString() == "123 4567 8901", "existing backend receives unchanged meeting argument");
    check(room->property("joinedPasscode").toString() == expectedPasscode, "separate alphanumeric passcode forwarded");
    check(passcode->property("text").toString() == expectedPasscode, "rejected join preserves inputs");
    room->setProperty("joinAccepted", true);
    QMetaObject::invokeMethod(join, "clicked");
    check(meeting->property("text").toString().trimmed().isEmpty(), "accepted join clears meeting");
    check(passcode->property("text").toString().isEmpty(), "accepted join clears passcode");
    openMenu();
    QMetaObject::invokeMethod(find("logsButton"), "clicked");
    check(console->property("opened").toInt() == 1, "backend console button works");
    check(!find("roomSettingsMenu")->property("visible").toBool(), "opening logs dismisses gear menu");
    // Install is never automatic: No/reject must not invoke the installer.
    QMetaObject::invokeMethod(devices.get(), "installSuggested");
    settle();
    auto *dialog = find("deviceInstallDialog");
    check(dialog->property("visible").toBool(), "missing-support popup opens");
    QMetaObject::invokeMethod(dialog, "reject");
    check(devices->property("installCalls").toInt() == 0, "declining installation changes nothing");
    QMetaObject::invokeMethod(devices.get(), "installSuggested");
    settle();
    QMetaObject::invokeMethod(dialog, "accept");
    check(devices->property("installCalls").toInt() == 1, "explicit acceptance invokes installer once");
    openMenu();
    QMetaObject::invokeMethod(find("applianceSettingsButton"), "clicked");
    check(controller.rootObject()->property("currentTab").toString() == "settings", "gear menu navigates to appliance settings");
    settle();
    check(!find("nativePreviewToggle")->property("checked").toBool(), "optional native camera preview stays off");
    QMetaObject::invokeMethod(find("cheeseTestButton"), "clicked");
    check(devices->property("cheeseLaunches").toInt() == 1, "Cheese button opens camera testing tool");
    QMetaObject::invokeMethod(find("pavucontrolButton"), "clicked");
    check(devices->property("pavucontrolLaunches").toInt() == 1, "Volume Control button works");
    const auto manualCommand = find("manualInstallCommand")->property("text").toString();
    check(manualCommand.contains("cheese pavucontrol") && !manualCommand.contains("qml6-module-qtmultimedia"),
          "manual installer offers alternative tools without Qt preview");
    devices->setProperty("cheeseReady", false);
    devices->setProperty("pavucontrolReady", false);
    check(!find("cheeseTestButton")->property("enabled").toBool() && !find("pavucontrolButton")->property("enabled").toBool(),
          "uninstalled tools cannot be launched");
    devices->setProperty("cheeseReady", true);
    devices->setProperty("pavucontrolReady", true);
    QMetaObject::invokeMethod(find("micTestButton"), "clicked");
    check(devices->property("micRunning").toBool(), "mic start control works");
    controller.rootObject()->setProperty("currentTab", "dial");
    settle();
    check(!devices->property("micRunning").toBool(), "leaving settings releases microphone");
    QTemporaryDir screenshots;
    const QString output = qEnvironmentVariable("OPENROOM_UI_SCREENSHOTS", screenshots.path());
    QDir().mkpath(output);
    for (const QSize size : {QSize(1920, 1080), QSize(1280, 720), QSize(800, 600), QSize(480, 640)}) {
        controller.resize(size);
        for (const QString tab : {"dial", "pair", "settings"}) {
            controller.rootObject()->setProperty("currentTab", tab);
            settle();
            check(find("mainKeypad")->property("visible").toBool() == (tab == "dial"), "keypad is on main join screen");
            check(controller.rootObject()->property("showLobby").toBool() == (tab == "dial" && size.width() >= 1050), "responsive lobby alongside keypad");
            if (tab == "dial" && size.width() >= 1280) {
                auto *joinItem = qobject_cast<QQuickItem *>(join);
                const QPointF bottom = joinItem->mapToItem(controller.rootObject(), QPointF(0, joinItem->height()));
                check(bottom.y() <= size.height() - 76, "join button stays clear of floating gear");
            }
            check(savePreview(controller, output + "/controller-" + tab + "-" + QString::number(size.width()) + ".png"), "controller screenshot");
        }
    }
    controller.rootObject()->setProperty("currentTab", "pair");
    auto *oauthClientId = find("oauthClientIdInput");
    auto *oauthClientSecret = find("oauthClientSecretInput");
    oauthClientId->setProperty("text", "public-oauth-client");
    oauthClientSecret->setProperty("text", "keyring-only-secret");
    check(QMetaObject::invokeMethod(find("saveOAuthCredentialsButton"), "clicked"),
          "OAuth credentials save button works");
    check(room->property("oauthSaveCalls").toInt() == 1,
          "OAuth credentials are forwarded to the backend once");
    room->setProperty("oauthCredentialsStored", true);
    settle();
    check(QMetaObject::invokeMethod(find("authorizeOAuthButton"), "clicked"),
          "OAuth device authorization button works");
    check(room->property("oauthAuthorizeCalls").toInt() == 1,
          "OAuth device authorization is forwarded to the backend once");
    room->setProperty("oauthVerificationUrl", "https://zoom.us/oauth/device");
    room->setProperty("oauthUserCode", "ABCD-1234");
    settle();
    check(find("removeOAuthCredentialsButton")->property("visible").toBool(),
          "OAuth keyring credentials can be removed from settings");
    check(QMetaObject::invokeMethod(find("removeOAuthCredentialsButton"), "clicked"),
          "OAuth keyring removal button works");
    check(room->property("oauthClearCalls").toInt() == 1,
          "OAuth keyring removal is forwarded to the backend once");
    room->setProperty("meetingSdkCredentialsStored", true);
    for (const QString status : {"ERROR", "AUTHENTICATING", "CONNECTED"}) {
        room->setProperty("zrcStatus", status);
        settle();
    }
    controller.resize(800, 850);
    room->setProperty("inMeeting", true);
    settle();
    check(find("mainStage")->property("visible").toBool(), "gallery visible in main meeting window");
    check(!find("mainKeypad")->property("visible").toBool(), "keypad hidden during meeting");
    check(qobject_cast<QQuickItem *>(find("mainStage"))->height() == controller.height(), "meeting stage fills screen without top or bottom bars");
    openMenu();
    check(find("audioSetupButton")->property("visible").toBool() && find("audioSetupButton")->property("enabled").toBool(), "audio setup available during meeting");
    QMetaObject::invokeMethod(find("audioSetupButton"), "clicked");
    check(devices->property("pavucontrolLaunches").toInt() == 2, "Volume Control accessible during test call");
    openMenu();
    QMetaObject::invokeMethod(find("mainAudioButton"), "clicked");
    check(room->property("audioMuted").toBool(), "main mute control works");
    QMetaObject::invokeMethod(find("mainVideoButton"), "clicked");
    check(room->property("videoMuted").toBool(), "main video control works");
    QMetaObject::invokeMethod(find("mainShareButton"), "clicked");
    check(room->property("screenSharing").toBool(), "main share control works");
    QMetaObject::invokeMethod(find("moreControlsButton"), "clicked");
    settle();
    check(find("meetingControlsDialog")->property("visible").toBool(), "advanced controls open on same screen");
    QMetaObject::invokeMethod(find("meetingControlsDialog"), "close");
    check(savePreview(controller, output + "/controller-in-meeting.png"), "meeting controls screenshot");

    QQuickView tv;
    tv.engine()->addImageProvider("meetingvideo", videoFixture());
    tv.rootContext()->setContextProperty("room", room.get());
    tv.setResizeMode(QQuickView::SizeRootObjectToView);
    tv.resize(1920, 1080);
    tv.setSource(QUrl("qrc:/MainTV.qml"));
    check(tv.status() == QQuickView::Ready, "TV loads");
    tv.show();
    settle();
    room->setProperty("inMeeting", false);
    for (const QSize size : {QSize(1920, 1080), QSize(800, 600), QSize(480, 600)}) {
        tv.resize(size);
        settle();
        check(savePreview(tv, output + "/tv-lobby-" + QString::number(size.width()) + ".png"), "lobby screenshot");
    }
    tv.resize(1280, 720);
    QVariantList participants;
    for (int i = 0; i < 4; ++i) {
        participants.append(QVariantMap{{"userId", i+1}, {"name", QString("Guest %1").arg(i+1)},
            {"micOn", i%2 == 0}, {"videoOn", i%2 == 0}, {"talking", i == 0},
            {"isSelf", i == 0}, {"role", i == 0 ? "Host" : ""}});
    }
    room->setProperty("participants", participants);
    room->setProperty("participantCount", 4);
    room->setProperty("inMeeting", true);
    settle();
    controller.resize(1280, 720);
    settle();
    auto *remoteVideo = findVisual(controller.rootObject(), "participantVideo-3");
    check(remoteVideo && remoteVideo->property("visible").toBool(), "remote PC camera frame is visible in main gallery");
    check(remoteVideo->property("source").toUrl().toString().startsWith("image://meetingvideo/3?frame="),
          "remote camera requests its own participant frame");
    const QString permissionMessage = "Ask the host to allow OpenRoom to record to computer so this Linux screen can display participant video.";
    room->setProperty("participantVideoStatus", permissionMessage);
    settle();
    auto *videoNotice = findVisual(controller.rootObject(), "participantVideoNotice");
    check(videoNotice && videoNotice->isVisible(), "video permission problem is visible in unified meeting screen");
    check(findVisual(controller.rootObject(), "participantVideoNoticeText")->property("text").toString() == permissionMessage,
          "video notice explains host action");
    check(savePreview(controller, output + "/main-video-permission.png"), "video permission notice screenshot");
    room->setProperty("participantVideoStatus", "");
    settle();
    check(!videoNotice->isVisible() && videoNotice->height() == 0, "video notice disappears when receiving starts");
    check(savePreview(controller, output + "/main-participants.png"), "main gallery and controls screenshot");
    openMenu();
    check(savePreview(controller, output + "/main-gear-menu.png"), "meeting controls and backend gear menu screenshot");
    QMetaObject::invokeMethod(find("mainEndButton"), "clicked");
    settle();
    check(find("endMeetingDialog")->property("visible").toBool(), "end opens confirmation controls");
    check(room->property("leaveCalls").toInt() == 0 && room->property("endCalls").toInt() == 0, "end requires confirmation");
    check(savePreview(controller, output + "/main-end-confirmation.png"), "main end confirmation screenshot");
    QMetaObject::invokeMethod(find("endMeetingDialog"), "reject");
    check(room->property("leaveCalls").toInt() == 0 && room->property("endCalls").toInt() == 0, "cancel keeps meeting active");
    openMenu();
    QMetaObject::invokeMethod(find("mainEndButton"), "clicked");
    settle();
    QMetaObject::invokeMethod(find("leaveMeetingButton"), "clicked");
    check(room->property("leaveCalls").toInt() == 1, "confirmed leave calls backend");
    openMenu();
    QMetaObject::invokeMethod(find("mainEndButton"), "clicked");
    settle();
    QMetaObject::invokeMethod(find("endMeetingForAllButton"), "clicked");
    check(room->property("endCalls").toInt() == 1, "confirmed end calls backend");
    openMenu();
    QMetaObject::invokeMethod(find("mainEndButton"), "clicked");
    settle();
    room->setProperty("inMeeting", false);
    settle();
    check(!find("meetingControlsDialog")->property("visible").toBool(), "meeting exit dismisses controls");
    check(!find("endMeetingDialog")->property("visible").toBool(), "meeting exit dismisses end confirmation");
    check(controller.rootObject()->property("currentTab").toString() == "dial", "meeting exit restores main keypad");
    room->setProperty("inMeeting", true);
    settle();
    check(savePreview(tv, output + "/tv-participants.png"), "participant gallery screenshot");
    check(!tv.rootObject()->findChild<QObject *>("lobbyCard")->property("visible").toBool(), "lobby hidden during meeting");
    if (qEnvironmentVariableIsSet("OPENROOM_TEST_CAMERA_MODULE")) {
        QQuickView cameraView;
        cameraView.setResizeMode(QQuickView::SizeRootObjectToView);
        cameraView.resize(640, 540);
        cameraView.setSource(QUrl("qrc:/components/CameraPreview.qml"));
        check(cameraView.status() == QQuickView::Ready, "native camera QML loads");
        cameraView.show();
        settle();
        QObject *camera = cameraView.rootObject()->findChild<QObject *>("diagnosticCamera");
        check(camera && !camera->property("active").toBool(), "camera stays off until explicit Start");
        cameraView.setSource(QUrl());
    }
    // Destroy QML consumers before their context fixtures to catch teardown
    // warnings without dangling room bindings.
    tv.setSource(QUrl());
    controller.setSource(QUrl());
    settle();
    for (const auto &warning : warnings) {
        // Offscreen platform notices are expected, QML/runtime issues are not.
        check(!warning.contains(".qml:") && !warning.contains("QQml") &&
              !warning.contains("ReferenceError") && !warning.contains("TypeError"),
              qPrintable(warning));
    }
    fprintf(stderr, "PASS: Single-screen keypad, responsive lobby, join contract, main meeting controls, logs, and mock gallery. No real SDK or meeting calls.\n");
    return 0;
}
