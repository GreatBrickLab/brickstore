# Copyright (C) 2004-2026 Robert Griebl
# SPDX-License-Identifier: GPL-3.0-only

set(TST_3RDPARTY_SOURCES
    ${CMAKE_SOURCE_DIR}/3rdparty/lzma/bs_lzma.cpp
    ${CMAKE_SOURCE_DIR}/3rdparty/lzma/lzmadec.c
    ${CMAKE_SOURCE_DIR}/3rdparty/minizip/ioapi.c
    ${CMAKE_SOURCE_DIR}/3rdparty/minizip/minizip.cpp
    ${CMAKE_SOURCE_DIR}/3rdparty/minizip/unzip.c
    ${CMAKE_SOURCE_DIR}/3rdparty/minizip/zip.c
    ${CMAKE_SOURCE_DIR}/3rdparty/qtdiag/qtdiag.cpp
    ${CMAKE_SOURCE_DIR}/3rdparty/qtsingleapplication/qtlockedfile.cpp
    ${CMAKE_SOURCE_DIR}/3rdparty/qtsingleapplication/qtlocalpeer.cpp
)
if (WIN32)
    list(APPEND TST_3RDPARTY_SOURCES
        ${CMAKE_SOURCE_DIR}/3rdparty/minizip/iowin32.c
        ${CMAKE_SOURCE_DIR}/3rdparty/qtsingleapplication/qtlockedfile_win.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/qwinevent.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/qwineventfilter.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/qwinfunctions.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/qwintaskbarbutton.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/qwintaskbarprogress.cpp
        ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras/windowsguidsdefs.cpp
    )
else()
    list(APPEND TST_3RDPARTY_SOURCES
        ${CMAKE_SOURCE_DIR}/3rdparty/qtsingleapplication/qtlockedfile_unix.cpp
    )
endif()

add_executable(tst_inlineadd
    tst_inlineadd.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/appstatistics.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/chunkreader.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/credentialsmanager.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/csvtokenizer.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/exception.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/memoryresource.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/persistentcookiejar.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/stopwatch.h
    ${CMAKE_SOURCE_DIR}/src/utility/transfer.cpp
    ${CMAKE_SOURCE_DIR}/src/utility/utility.cpp
    ${TST_3RDPARTY_SOURCES}
)

set(TST_QRC_FILES
    ${CMAKE_SOURCE_DIR}/translations/translations.json
    ${CMAKE_SOURCE_DIR}/assets/generated-app-icons/brickstore.png
    ${CMAKE_SOURCE_DIR}/assets/generated-app-icons/brickstore_doc.png
)
foreach(_f IN LISTS ICONS_QRC FLAGS_QRC)
    if (IS_ABSOLUTE "${_f}")
        list(APPEND TST_QRC_FILES "${_f}")
    else()
        list(APPEND TST_QRC_FILES "${CMAKE_SOURCE_DIR}/${_f}")
    endif()
endforeach()

qt_add_resources(tst_inlineadd tst_brickstore_qrc
    PREFIX /
    BASE "${CMAKE_SOURCE_DIR}"
    FILES ${TST_QRC_FILES}
)

qt_add_resources(tst_inlineadd tst_cockpit_sounds_qrc PREFIX /cockpit-sounds BASE ../src/desktop/sounds FILES
    ../src/desktop/sounds/claude_studio/double_check.wav
    ../src/desktop/sounds/claude_studio/drawer_switched.wav
    ../src/desktop/sounds/claude_studio/merged_part.wav
    ../src/desktop/sounds/claude_studio/new_drawer.wav
    ../src/desktop/sounds/claude_studio/new_part.wav
    ../src/desktop/sounds/claude_studio/not_recognized.wav
    ../src/desktop/sounds/claude_studio/rare_color.wav
    ../src/desktop/sounds/claude_studio/row_deleted.wav
    ../src/desktop/sounds/claude_studio/row_undone.wav
    ../src/desktop/sounds/cozy_rpg/double_check.wav
    ../src/desktop/sounds/cozy_rpg/drawer_switched.wav
    ../src/desktop/sounds/cozy_rpg/merged_part.wav
    ../src/desktop/sounds/cozy_rpg/new_drawer.wav
    ../src/desktop/sounds/cozy_rpg/new_part.wav
    ../src/desktop/sounds/cozy_rpg/not_recognized.wav
    ../src/desktop/sounds/cozy_rpg/rare_color.wav
    ../src/desktop/sounds/cozy_rpg/row_deleted.wav
    ../src/desktop/sounds/cozy_rpg/row_undone.wav
    ../src/desktop/sounds/pinball_workshop/double_check.wav
    ../src/desktop/sounds/pinball_workshop/drawer_switched.wav
    ../src/desktop/sounds/pinball_workshop/merged_part.wav
    ../src/desktop/sounds/pinball_workshop/new_drawer.wav
    ../src/desktop/sounds/pinball_workshop/new_part.wav
    ../src/desktop/sounds/pinball_workshop/not_recognized.wav
    ../src/desktop/sounds/pinball_workshop/rare_color.wav
    ../src/desktop/sounds/pinball_workshop/row_deleted.wav
    ../src/desktop/sounds/pinball_workshop/row_undone.wav
    ../src/desktop/sounds/retro_arcade/double_check.wav
    ../src/desktop/sounds/retro_arcade/drawer_switched.wav
    ../src/desktop/sounds/retro_arcade/merged_part.wav
    ../src/desktop/sounds/retro_arcade/new_drawer.wav
    ../src/desktop/sounds/retro_arcade/new_part.wav
    ../src/desktop/sounds/retro_arcade/not_recognized.wav
    ../src/desktop/sounds/retro_arcade/rare_color.wav
    ../src/desktop/sounds/retro_arcade/row_deleted.wav
    ../src/desktop/sounds/retro_arcade/row_undone.wav
)

target_include_directories(tst_inlineadd PRIVATE
    ${CMAKE_SOURCE_DIR}/3rdparty
    ${CMAKE_SOURCE_DIR}/3rdparty/qtsingleapplication
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}/src/generated
)
if (WIN32)
    target_include_directories(tst_inlineadd PRIVATE ${CMAKE_SOURCE_DIR}/3rdparty/qtwinextras)
endif()

target_link_libraries(tst_inlineadd PRIVATE
    desktop_module
    common_module
    bricklink_module
    ldraw_module
    scanner_module
    Qt6::Test
    Qt6::Widgets
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Core
    Qt6::CorePrivate
    Qt6::Network
    Qt6::Xml
    Qt6::Concurrent
    QCoro6::Core
)

find_package(Qt6 REQUIRED COMPONENTS Qml Quick QuickWidgets)
target_link_libraries(tst_inlineadd PRIVATE Qt6::Qml Qt6::Quick Qt6::QuickWidgets)

if (NOT WIN32 AND NOT WASM)
    find_package(ZLIB REQUIRED)
    target_link_libraries(tst_inlineadd PRIVATE ${ZLIB_LIBRARIES})
endif()
if (LINUX AND TBB_FOUND)
    target_link_libraries(tst_inlineadd PRIVATE TBB::tbb)
endif()
if (TARGET PkgConfig::LIBSECRET)
    target_link_libraries(tst_inlineadd PRIVATE PkgConfig::LIBSECRET)
endif()
if (WIN32)
    target_link_libraries(tst_inlineadd PRIVATE user32 advapi32 wininet version)
endif()

if (BS_PHONE_RELAY)
    target_link_libraries(tst_inlineadd PRIVATE Qt6::WebSockets)
endif()

add_test(NAME tst_inlineadd COMMAND tst_inlineadd)
file(MAKE_DIRECTORY "+v+/isolated-test-settings")
set_tests_properties(tst_inlineadd PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;BRICKSTORE_TEST_SETTINGS=+v+/isolated-test-settings/settings.ini")
