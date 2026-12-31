#include <QGuiApplication>
#include <QQuickView>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickImageProvider>
#include <QMetaProperty>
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
#include "../src/BrowserLauncher.h"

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
    BrowserLauncher browserLauncher;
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
    controller.rootContext()->setContextProperty("browserLauncher", &browserLauncher);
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
        if (room->property("inMeeting").toBool())
            QMetaObject::invokeMethod(find("meetingToolbar"), "settingsRequested");
        else
            check(QMetaObject::invokeMethod(find("settingsGearButton"), "clicked"), "settings gear click");
        settle();
        check(find("roomSettingsView")->property("visible").toBool(), "settings opens light sidebar shell");
        QMetaObject::invokeMethod(find("settingsNavHelp"), "clicked");
        QMetaObject::invokeMethod(find("settingsAdvancedButton"), "clicked");
        settle();
        check(find("roomSettingsMenu")->property("visible").toBool(), "Help opens advanced room controls");
    };
    check(controller.rootObject()->property("currentTab").toString() == "home", "startup opens reference lobby");
    check(find("lobbyWordmark")->property("text").toString() == "Bigbuddi", "lobby displays the Bigbuddi name");
    check(!find("mainKeypad")->property("visible").toBool(), "keypad stays behind Join action");
    check(!findVisual(controller.rootObject(), "lobbyboardButton"), "Whiteboard is removed from the lobby");
    QMetaObject::invokeMethod(find("lobbyjoinButton"), "clicked");
    settle();
    check(find("mainKeypad")->property("visible").toBool(), "lobby Join opens keypad");
    QObject *meeting = find("meetingInput");
    QObject *passcode = find("passcodeInput");
    QObject *key7 = find("key7");
    QObject *join = find("joinButton");
    meeting->setProperty("text", "");
    meeting->setProperty("cursorPosition", 0);
    qobject_cast<QQuickItem *>(meeting)->forceActiveFocus();
    for (const QChar digit : QString("12345678901")) {
        const auto key = QString("key") + digit;
        check(QMetaObject::invokeMethod(find(qPrintable(key)), "clicked"), "meeting keypad click");
    }
    check(meeting->property("text").toString() == "123 4567 8901",
          "display keypad enters all eleven meeting digits across mask separators");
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
    QMetaObject::invokeMethod(find("settingsNavHelp"), "clicked");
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
    for (const QSize size : {QSize(1920, 1080), QSize(1280, 720), QSize(1024, 768), QSize(800, 600), QSize(480, 640)}) {
        controller.resize(size);
        for (const QString tab : {"home", "dial", "pair", "settings"}) {
            controller.rootObject()->setProperty("currentTab", tab);
            settle();
            check(find("mainKeypad")->property("visible").toBool() == (tab == "dial"), "keypad is on main join screen");
            check(controller.rootObject()->property("showLobby").toBool() == (tab == "home"), "lobby is the primary home view at every size");
            if (tab == "dial" && size.width() >= 1280) {
                auto *joinItem = qobject_cast<QQuickItem *>(join);
                const QPointF bottom = joinItem->mapToItem(controller.rootObject(), QPointF(0, joinItem->height()));
                check(bottom.y() <= size.height() - 16, "join button stays within its modal");
            }
            if (tab == "settings") {
                auto *settings = qobject_cast<QQuickItem *>(find("roomSettingsView"));
                auto *sidebar = qobject_cast<QQuickItem *>(find("settingsSidebar"));
                auto *panel = qobject_cast<QQuickItem *>(find("settingsPagePanel"));
                const auto rightEdge = panel->mapToItem(settings, QPointF(panel->width(), 0));
                check(sidebar->width() < settings->width() / 2 && panel->width() > settings->width() / 2
                      && rightEdge.x() <= settings->width(), "settings navigation leaves room for the entire page");
            }
            check(savePreview(controller, output + "/controller-" + tab + "-" + QString::number(size.width()) + ".png"), "controller screenshot");
        }
    }
    controller.resize(1280, 720);
    controller.rootObject()->setProperty("currentTab", "settings");
    for(const QString page : {"General", "Microphone", "Speaker", "Camera", "Displays", "Statistics", "Network", "Help", "About"}) {
        QMetaObject::invokeMethod(find(qPrintable("settingsNav" + page)), "clicked");
        settle();
        check(find("roomSettingsView")->property("selectedPage").toString() == page, "settings category navigation");
        check(savePreview(controller, output + "/settings-" + page.toLower() + ".png"), "settings category screenshot");
    }
    QMetaObject::invokeMethod(find("settingsNavMicrophone"), "clicked");
    QMetaObject::invokeMethod(find("settingsMicTestButton"), "clicked");
    check(devices->property("micRunning").toBool(), "sidebar microphone test starts input meter");
    QMetaObject::invokeMethod(find("settingsNavSpeaker"), "clicked");
    check(!devices->property("micRunning").toBool(), "switching settings category releases microphone");
    QMetaObject::invokeMethod(find("closeSettingsButton"), "clicked");
    check(controller.rootObject()->property("currentTab").toString() == "home", "settings close returns to lobby");
    QMetaObject::invokeMethod(find("lobbySignInButton"), "clicked");
    settle();
    check(find("zoomAuthenticationView")->property("visible").toBool(), "lobby sign-in opens Zoom SDK authentication");
    auto *sdkClientId = find("meetingSdkClientIdInput");
    auto *sdkSecret = find("meetingSdkClientSecretInput");
    const auto echoMode = sdkSecret->metaObject()->property(sdkSecret->metaObject()->indexOfProperty("echoMode")).enumerator();
    check(QByteArray(echoMode.valueToKey(sdkSecret->property("echoMode").toInt())) == "Password",
          "Meeting SDK secret stays masked");
    sdkClientId->setProperty("text", "test-sdk-client");
    sdkSecret->setProperty("text", "test-secret");
    QMetaObject::invokeMethod(find("saveMeetingSdkCredentialsButton"), "clicked");
    check(room->property("sdkCredentialSaveCalls").toInt() == 1 && sdkSecret->property("text").toString().isEmpty(),
          "redesigned credentials form saves through the backend and clears the secret");
    auto *oauthClientId = find("oauthClientIdInput");
    oauthClientId->setProperty("text", "public-oauth-client");
    check(QMetaObject::invokeMethod(find("saveOAuthCredentialsButton"), "clicked"),
          "Public OAuth Client ID save button works");
    check(room->property("oauthSaveCalls").toInt() == 1,
          "OAuth credentials are forwarded to the backend once");
    room->setProperty("oauthCredentialsStored", true);
    settle();
    check(QMetaObject::invokeMethod(find("authorizeOAuthButton"), "clicked"),
          "OAuth PKCE authorization button works");
    check(room->property("oauthAuthorizeCalls").toInt() == 1,
          "OAuth PKCE authorization is forwarded to the backend once");
    room->setProperty("oauthVerificationUrl", "https://zoom.us/oauth/authorize");
    settle();
    check(find("oauthVerificationLink")->property("text").toString().contains("href="),
          "OAuth authorization URL is rendered as a clickable link");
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
    check(!findVisual(controller.rootObject(), "toolbarWhiteboardButton"), "Whiteboard is removed from the meeting toolbar");
    check(find("mainStage")->property("visible").toBool(), "gallery visible in main meeting window");
    check(!find("mainKeypad")->property("visible").toBool(), "keypad hidden during meeting");
    check(find("meetingToolbar")->property("visible").toBool(), "meeting toolbar visible during call");
    auto *galleryItem = qobject_cast<QQuickItem *>(find("participantGallery"));
    auto *toolbarItem = qobject_cast<QQuickItem *>(find("meetingToolbar"));
    check(toolbarItem->width() < controller.width(), "meeting toolbar floats inside viewport margins");
    check(galleryItem->mapToItem(controller.rootObject(), QPointF(0, galleryItem->height())).y()
              <= toolbarItem->y(), "gallery reserves room above floating toolbar");
    QMetaObject::invokeMethod(find("toolbarAudioButton"), "clicked");
    check(room->property("audioMuted").toBool(), "toolbar microphone controls backend");
    check(find("toolbarAudioButton")->property("slashed").toBool(), "muted microphone has red slash");
    QMetaObject::invokeMethod(find("toolbarAudioButton"), "clicked");
    QMetaObject::invokeMethod(find("toolbarVideoButton"), "clicked");
    check(room->property("videoMuted").toBool(), "toolbar camera controls backend");
    QMetaObject::invokeMethod(find("toolbarVideoButton"), "clicked");
    QMetaObject::invokeMethod(find("toolbarShareButton"), "clicked");
    settle();
    check(find("toolbarShareDialog")->property("visible").toBool(), "screen sharing requires explicit confirmation");
    check(!room->property("screenSharing").toBool(), "share button does not expose screen before confirmation");
    QMetaObject::invokeMethod(find("toolbarShareDialog"), "reject");
    QMetaObject::invokeMethod(find("toolbarShareButton"), "clicked");
    settle();
    QMetaObject::invokeMethod(find("toolbarStartShareButton"), "clicked");
    check(room->property("screenSharing").toBool(), "confirmed share reaches backend");
    QMetaObject::invokeMethod(find("toolbarShareButton"), "clicked");
    check(!room->property("screenSharing").toBool(), "stop share reaches backend immediately");
    QMetaObject::invokeMethod(find("toolbarChatButton"), "clicked");
    settle();
    check(find("toolbarChatDialog")->property("visible").toBool(), "chat panel opens");
    find("toolbarChatInput")->setProperty("text", "Hello everyone");
    QMetaObject::invokeMethod(find("toolbarSendChatButton"), "clicked");
    check(find("toolbarChatInput")->property("text").toString() == "Hello everyone", "failed send preserves chat draft");
    room->setProperty("chatAccepted", true);
    QMetaObject::invokeMethod(find("toolbarSendChatButton"), "clicked");
    check(room->property("lastChatMessage").toString() == "Hello everyone", "chat sends compose text to backend");
    check(find("toolbarChatInput")->property("text").toString().isEmpty(), "successful send clears draft");
    QMetaObject::invokeMethod(find("toolbarChatDialog"), "close");
    QMetaObject::invokeMethod(find("toolbarHostButton"), "clicked");
    settle();
    check(!find("toolbarLockButton")->property("enabled").toBool(), "host operations disabled for attendee");
    room->setProperty("hostToolsAvailable", true);
    QMetaObject::invokeMethod(find("toolbarLockButton"), "clicked");
    check(room->property("meetingLocked").toBool(), "host lock reaches backend");
    QMetaObject::invokeMethod(find("toolbarHostDialog"), "close");
    QMetaObject::invokeMethod(find("toolbarParticipantsButton"), "clicked");
    settle();
    check(find("toolbarParticipantsDialog")->property("visible").toBool(), "participants panel opens");
    QMetaObject::invokeMethod(find("toolbarParticipantsDialog"), "close");
    check(find("toolbarEndButton")->property("width").toReal() <= find("toolbarAudioButton")->property("width").toReal(),
          "Leave stays within a single toolbar slot");
    QMetaObject::invokeMethod(find("toolbarEndButton"), "clicked");
    settle();
    check(find("endMeetingDialog")->property("visible").toBool(), "toolbar end opens existing confirmation");
    check(room->property("leaveCalls").toInt() == 0 && room->property("endCalls").toInt() == 0, "toolbar end never ends a call without confirmation");
    QMetaObject::invokeMethod(find("stayInMeetingButton"), "clicked");
    settle();
    check(!find("endMeetingDialog")->property("visible").toBool()
          && room->property("leaveCalls").toInt() == 0 && room->property("endCalls").toInt() == 0,
          "Stay in meeting closes the prompt without affecting the call");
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
    settle();
    check(find("toolbarShareDialog")->property("visible").toBool()
          && !room->property("screenSharing").toBool(), "main Share prompts before capturing the screen");
    QMetaObject::invokeMethod(find("toolbarStartShareButton"), "clicked");
    check(room->property("screenSharing").toBool(), "main share control works");
    openMenu();
    QMetaObject::invokeMethod(find("moreControlsButton"), "clicked");
    settle();
    check(find("meetingControlsDialog")->property("visible").toBool(), "advanced controls open on same screen");
    QMetaObject::invokeMethod(find("advancedLeaveButton"), "clicked");
    settle();
    check(!find("meetingControlsDialog")->property("visible").toBool()
          && find("endMeetingDialog")->property("visible").toBool(),
          "advanced controls use the same leave confirmation as the toolbar");
    QMetaObject::invokeMethod(find("stayInMeetingButton"), "clicked");
    check(savePreview(controller, output + "/controller-in-meeting.png"), "meeting controls screenshot");
    QMetaObject::invokeMethod(find("toolbarMoreButton"), "clicked");
    settle();
    check(find("toolbarMorePopup")->property("visible").toBool(), "More opens icon grid popover");
    check(savePreview(controller, output + "/meeting-more.png"), "More popover screenshot");
    QMetaObject::invokeMethod(find("toolbarReactButton"), "clicked");
    settle();
    check(!find("toolbarMorePopup")->property("visible").toBool(), "opening React dismisses More");
    check(find("toolbarReactPopup")->property("visible").toBool(), "React opens reaction popover");
    check(savePreview(controller, output + "/meeting-react.png"), "React popover screenshot");
    QMetaObject::invokeMethod(find("toolbarReaction-0"), "clicked");
    settle();
    auto *reaction = find("meetingReactionOverlay");
    check(reaction && reaction->property("visible").toBool()
          && reaction->property("emoji").toString() == QString::fromUtf8("👏"),
          "Selecting an emoji displays it on the meeting stage");
    find("meetingToolbar")->setProperty("animateReactions", false);
    QMetaObject::invokeMethod(find("toolbarReactButton"), "clicked");
    settle();
    QMetaObject::invokeMethod(find("toolbarReaction-1"), "clicked");
    settle();
    check(reaction && reaction->property("visible").toBool()
          && reaction->property("emoji").toString() == QString::fromUtf8("👍")
          && reaction->property("lift").toReal() == 0,
          "Reactions remain visible with animation off");
    find("meetingToolbar")->setProperty("animateReactions", true);
    QMetaObject::invokeMethod(find("toolbarViewButton"), "clicked");
    settle();
    check(find("toolbarViewPopup")->property("visible").toBool(), "View opens display options");
    QMetaObject::invokeMethod(find("toolbarSpeakerButton"), "clicked");
    check(room->property("layoutMode").toString() == "speaker", "speaker view reaches layout state");
    QMetaObject::invokeMethod(find("toolbarGalleryButton"), "clicked");
    check(savePreview(controller, output + "/meeting-view.png"), "View popover screenshot");
    QMetaObject::invokeMethod(find("toolbarViewPopup"), "close");
    QMetaObject::invokeMethod(find("meetingInfoButton"), "clicked");
    settle();
    check(find("meetingInfoPopup")->property("visible").toBool(), "meeting information opens");
    check(savePreview(controller, output + "/meeting-info.png"), "meeting information screenshot");
    QMetaObject::invokeMethod(find("meetingInfoPopup"), "close");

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
    find("meetingToolbar")->setProperty("hideSelfView", true);
    settle();
    check(find("participantGallery")->property("count").toInt() == 3, "hide self view filters self participant");
    find("meetingToolbar")->setProperty("showNonVideoParticipants", false);
    settle();
    check(find("participantGallery")->property("count").toInt() == 1, "non-video filter retains remote video");
    find("meetingToolbar")->setProperty("hideSelfView", false);
    find("meetingToolbar")->setProperty("showNonVideoParticipants", true);
    settle();
    auto *remoteVideo = findVisual(controller.rootObject(), "participantVideo-3");
    check(remoteVideo && remoteVideo->property("visible").toBool(), "remote PC camera frame is visible in main gallery");
    check(remoteVideo->property("source").toUrl().toString().startsWith("image://meetingvideo/3?frame="),
          "remote camera requests its own participant frame");
    auto reducedParticipants = participants;
    auto pausedParticipant = participants.at(2).toMap();
    pausedParticipant.insert("videoSubscribed", false);
    reducedParticipants[2] = pausedParticipant;
    room->setProperty("participants", reducedParticipants);
    settle();
    remoteVideo = findVisual(controller.rootObject(), "participantVideo-3");
    check(remoteVideo && !remoteVideo->property("visible").toBool()
          && remoteVideo->property("source").toUrl().isEmpty(),
          "a video removed by the subscription limit releases its displayed frame");
    room->setProperty("participants", participants);
    settle();
    const QString permissionMessage = "Ask the host to allow Bigbuddi to record to computer so this Linux screen can display participant video.";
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
    QQmlComponent rtmsFixture(controller.engine());
    rtmsFixture.setData("import QtQuick; QtObject { property bool hasFrame: true; property int frameRevision: 7; property string status: 'Synthetic RTMS video'; property int reconnectCalls: 0; function reconnect() { reconnectCalls++ } }", QUrl());
    std::unique_ptr<QObject> rtms(rtmsFixture.create());
    check(bool(rtms), "RTMS fixture loads");
    room->setProperty("rtmsVideoSource", QVariant::fromValue(rtms.get()));
    room->setProperty("rtmsVideoEnabled", true);
    settle();
    auto *rtmsPane = findVisual(controller.rootObject(), "rtmsVideoPane");
    auto *rtmsFrame = findVisual(controller.rootObject(), "rtmsVideoFrame");
    check(rtmsPane && rtmsPane->isVisible() && rtmsFrame && rtmsFrame->isVisible(),
          "RTMS video pane displays native frames");
    check(rtmsFrame->property("source").toUrl().toString() == "image://meetingvideo/1?frame=7",
          "RTMS uses its own surface instead of assuming participant ID equivalence");
    check(!findVisual(controller.rootObject(), "participantGallery")->isVisible(),
          "RTMS mode hides the per-participant gallery");
    QMetaObject::invokeMethod(rtmsPane, "reconnectRequested");
    check(rtms->property("reconnectCalls").toInt() == 1, "RTMS reconnect reaches the receiver");
    check(savePreview(controller, output + "/main-rtms-video.png"), "RTMS native pane screenshot");
    rtms->setProperty("hasFrame", false);
    settle();
    check(!rtmsFrame->isVisible(), "RTMS disconnect hides the last frame");
    room->setProperty("rtmsVideoEnabled", false);
    room->setProperty("rtmsVideoSource", QVariant());
    settle();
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
    check(controller.rootObject()->property("currentTab").toString() == "home", "meeting exit restores lobby");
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
