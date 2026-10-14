cmake_minimum_required(VERSION 3.16)
project(OpenRoomNative VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network)

set(OPENROOM_BACKEND "AUTO" CACHE STRING "Zoom backend: AUTO, MEETING, or ZRC")
set_property(CACHE OPENROOM_BACKEND PROPERTY STRINGS AUTO MEETING ZRC)
string(TOUPPER "${OPENROOM_BACKEND}" OPENROOM_BACKEND)
if(NOT OPENROOM_BACKEND MATCHES "^(AUTO|MEETING|ZRC)$")
    message(FATAL_ERROR "OPENROOM_BACKEND must be AUTO, MEETING, or ZRC")
endif()

option(OPENROOM_BUILD_UI_TESTS "Build UI smoke tests with a fake room (no SDK calls)" OFF)
if(OPENROOM_BUILD_UI_TESTS)
    enable_testing()
    add_executable(test_ui tests/test_ui.cpp tests/ui-test.qrc qml/qml.qrc
        src/MeetingVideoProvider.h src/MeetingVideoProvider.cpp)
    target_link_libraries(test_ui PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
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
    qml/qml.qrc
)

if(OPENROOM_BACKEND STREQUAL "MEETING")
    list(APPEND SOURCES src/MeetingSDKAdapter.h src/MeetingSDKAdapter.cpp)
else()
    list(APPEND SOURCES src/ZRCSDKAdapter.h src/ZRCSDKAdapter.cpp)
endif()

add_executable(openroom_native ${SOURCES})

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
    target_link_libraries(openroom_native PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/libmeetingsdk.so
        Qt6Keychain::Qt6Keychain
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
    add_library(meeting_sdk_native_header_check OBJECT EXCLUDE_FROM_ALL
        src/MeetingSDKAdapter.h
        src/MeetingSDKAdapter.cpp
    )
    target_compile_definitions(meeting_sdk_native_header_check PRIVATE USE_NATIVE_MEETING_SDK=1)
    target_include_directories(meeting_sdk_native_header_check PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zoom-meeting-sdk/h
    )
    target_link_libraries(meeting_sdk_native_header_check PRIVATE Qt6::Core Qt6::Network)
    target_link_libraries(meeting_sdk_native_header_check PRIVATE Qt6Keychain::Qt6Keychain)
endif()

install(TARGETS openroom_native RUNTIME DESTINATION bin)

option(OPENROOM_BUILD_CONSOLE_TESTS "Build the backend console smoke tests" OFF)
if(OPENROOM_BUILD_CONSOLE_TESTS AND UNIX)
    enable_testing()
    add_executable(test_backend_console tests/test_backend_console.cpp
        src/BackendConsole.h src/BackendConsole.cpp qml/qml.qrc)
    target_include_directories(test_backend_console PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_backend_console PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
    add_test(NAME backend_console COMMAND test_backend_console)
    set_tests_properties(backend_console PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
endif()
