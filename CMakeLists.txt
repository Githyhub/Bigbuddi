cmake_minimum_required(VERSION 3.16)
project(OpenRoomNative VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network)

if(COMMAND qt6_add_big_resources AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.17)
    # Embed the emoji font without compiling a multi-megabyte C++ initializer.
    qt6_add_big_resources(OPENROOM_UI_RESOURCES qml/qml.qrc)
else()
    set(OPENROOM_UI_RESOURCES qml/qml.qrc)
endif()

set(OPENROOM_PUBLIC_OAUTH_CLIENT_ID "3U2ZO5XnSaOA13AJ4lVm1g" CACHE STRING "Default non-secret Zoom Public OAuth Client ID")
if(NOT OPENROOM_PUBLIC_OAUTH_CLIENT_ID MATCHES "^[A-Za-z0-9_-]*$")
    message(FATAL_ERROR "OPENROOM_PUBLIC_OAUTH_CLIENT_ID must contain only letters, digits, underscore, or hyphen")
endif()
configure_file(src/OpenRoomBuildConfig.h.in generated/OpenRoomBuildConfig.h @ONLY)
add_library(openroom_oauth_policy STATIC src/OAuthNavigationPolicy.h src/OAuthNavigationPolicy.cpp
    src/PublicOAuthConfig.h src/PublicOAuthConfig.cpp
    src/EmbeddedBrowserEnvironment.h src/EmbeddedBrowserEnvironment.cpp)
target_include_directories(openroom_oauth_policy PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(openroom_oauth_policy PUBLIC Qt6::Core)

set(OPENROOM_BACKEND "AUTO" CACHE STRING "Zoom backend: AUTO, MEETING, or ZRC")
set_property(CACHE OPENROOM_BACKEND PROPERTY STRINGS AUTO MEETING ZRC)
string(TOUPPER "${OPENROOM_BACKEND}" OPENROOM_BACKEND)
if(NOT OPENROOM_BACKEND MATCHES "^(AUTO|MEETING|ZRC)$")
    message(FATAL_ERROR "OPENROOM_BACKEND must be AUTO, MEETING, or ZRC")
endif()

option(OPENROOM_BUILD_UI_TESTS "Build UI smoke tests with a fake room (no SDK calls)" OFF)
if(OPENROOM_BUILD_UI_TESTS)
    enable_testing()
    add_executable(test_browser tests/test_oauth_launcher.cpp src/BrowserLauncher.h src/BrowserLauncher.cpp)
    target_link_libraries(test_browser PRIVATE Qt6::Core Qt6::Gui openroom_oauth_policy)
    add_test(NAME browser_launch COMMAND test_browser)
    add_executable(test_ui tests/test_ui.cpp tests/ui-test.qrc ${OPENROOM_UI_RESOURCES}
        src/MeetingVideoProvider.h src/MeetingVideoProvider.cpp src/BrowserLauncher.h src/BrowserLauncher.cpp)
    target_link_libraries(test_ui PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 openroom_oauth_policy)
    add_test(NAME ui_smoke COMMAND test_ui)
    set_tests_properties(ui_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
    add_executable(test_devices tests/test_devices.cpp src/DeviceDiagnostics.h src/DeviceDiagnostics.cpp)
    target_include_directories(test_devices PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_devices PRIVATE Qt6::Core)
    add_test(NAME device_diagnostics COMMAND test_devices)
endif()

set(IS_ARM64 FALSE)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(IS_ARM64 TRUE)
endif()

if(OPENROOM_BACKEND STREQUAL "AUTO")
    if(IS_ARM64 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/libmeetingsdk.so")
        set(OPENROOM_BACKEND "MEETING")
    else()
        set(OPENROOM_BACKEND "ZRC")
    endif()
endif()

file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/openroom-backend.txt" CONTENT "${OPENROOM_BACKEND}\n")

if(OPENROOM_BACKEND STREQUAL "MEETING")
    find_package(Qt6Keychain REQUIRED)
    add_compile_definitions(USE_MEETING_SDK_BACKEND=1)
    if(IS_ARM64)
        set(USE_NATIVE_MEETING_SDK TRUE)
        add_compile_definitions(USE_NATIVE_MEETING_SDK=1)
        message(STATUS "Backend: Zoom Meeting SDK endpoint (native ARM64)")
    else()
        set(USE_NATIVE_MEETING_SDK FALSE)
        message(WARNING "Backend: Meeting SDK compile-only fallback; supplied library is ARM64 but target is ${CMAKE_SYSTEM_PROCESSOR}")
    endif()
else()
    if(IS_ARM64)
        set(USE_NATIVE_ZRC_LIB TRUE)
        add_compile_definitions(USE_NATIVE_ZRC_LIB=1)
        message(STATUS "Backend: Zoom Rooms Controller SDK (native ARM64)")
    else()
        set(USE_NATIVE_ZRC_LIB FALSE)
        message(STATUS "Backend: Zoom Rooms Controller SDK host emulation (${CMAKE_SYSTEM_PROCESSOR})")
    endif()
endif()

set(SOURCES
    src/main.cpp
    src/BrowserLauncher.h
    src/BrowserLauncher.cpp
    src/BackendConsole.h
    src/BackendConsole.cpp
    src/DeviceDiagnostics.h
    src/DeviceDiagnostics.cpp
    src/RoomEngine.h
    src/RoomEngine.cpp
    src/CSAPIServer.h
    src/CSAPIServer.cpp
    src/MeetingVideoProvider.h
    src/MeetingVideoProvider.cpp
    ${OPENROOM_UI_RESOURCES}
)

if(OPENROOM_BACKEND STREQUAL "MEETING")
    list(APPEND SOURCES src/MeetingSDKAdapter.h src/MeetingSDKAdapter.cpp)
else()
    list(APPEND SOURCES src/ZRCSDKAdapter.h src/ZRCSDKAdapter.cpp)
endif()

add_executable(openroom_native ${SOURCES})
target_link_libraries(openroom_native PRIVATE openroom_oauth_policy)
include(cmake/EmbeddedOAuth.cmake)
include(cmake/WebMeetingGallery.cmake)

option(OPENROOM_ENABLE_RTMS "Build the optional RTMS native video receiver and preview" OFF)
if(OPENROOM_ENABLE_RTMS)
    include(cmake/Rtms.cmake)
endif()

target_include_directories(openroom_native PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/zrcsdk/include
    ${CMAKE_CURRENT_SOURCE_DIR}/zrcsdk/include/ServiceComponents
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/h
)

target_link_libraries(openroom_native PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
)

if(USE_NATIVE_ZRC_LIB)
    target_link_directories(openroom_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/zrcsdk/libs)
    target_link_libraries(openroom_native PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/zrcsdk/libs/libZRCSdk.so
        pthread
        dl
        atomic
    )
endif()

if(USE_NATIVE_MEETING_SDK)
    find_package(X11 REQUIRED)
    target_link_libraries(openroom_native PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/libmeetingsdk.so
        Qt6Keychain::Qt6Keychain
        X11::X11
        pthread
        dl
        atomic
    )
    set_target_properties(openroom_native PROPERTIES
        BUILD_RPATH "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk;${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/qt_libs;${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/libglib2/lib"
        INSTALL_RPATH "$ORIGIN/../lib/openroom;$ORIGIN/../lib/openroom/qt_libs;$ORIGIN/../lib/openroom/libglib2/lib"
    )
endif()

# The distributed Meeting SDK library is ARM64-only. On another development
# host this opt-in object target still compiles the native code path against
# the exact bundled headers, without attempting an impossible cross-arch link.
if(OPENROOM_BACKEND STREQUAL "MEETING" AND NOT USE_NATIVE_MEETING_SDK)
    find_package(X11 REQUIRED)
    add_library(meeting_sdk_native_header_check OBJECT EXCLUDE_FROM_ALL
        src/MeetingSDKAdapter.h
        src/MeetingSDKAdapter.cpp
    )
    target_compile_definitions(meeting_sdk_native_header_check PRIVATE USE_NATIVE_MEETING_SDK=1)
    if(OPENROOM_ENABLE_WEB_MEETING_GALLERY)
        target_compile_definitions(meeting_sdk_native_header_check PRIVATE USE_WEB_MEETING_GALLERY=1)
    endif()
    target_include_directories(meeting_sdk_native_header_check PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/h
    )
    target_link_libraries(meeting_sdk_native_header_check PRIVATE Qt6::Core Qt6::Gui Qt6::Network)
    if(OPENROOM_ENABLE_RTMS)
        target_compile_definitions(meeting_sdk_native_header_check PRIVATE USE_RTMS_SDK=1)
    endif()
    target_link_libraries(meeting_sdk_native_header_check PRIVATE Qt6Keychain::Qt6Keychain X11::X11)
endif()

install(TARGETS openroom_native RUNTIME DESTINATION bin)

option(OPENROOM_BUILD_CONSOLE_TESTS "Build the backend console smoke tests" OFF)
if(OPENROOM_BUILD_CONSOLE_TESTS AND UNIX)
    enable_testing()
    add_executable(test_backend_console tests/test_backend_console.cpp
        src/BackendConsole.h src/BackendConsole.cpp ${OPENROOM_UI_RESOURCES})
    target_include_directories(test_backend_console PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_backend_console PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
    add_test(NAME backend_console COMMAND test_backend_console)
    set_tests_properties(backend_console PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
endif()
