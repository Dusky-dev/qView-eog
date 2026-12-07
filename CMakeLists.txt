cmake_minimum_required(VERSION 3.16)

project(qView VERSION 1.4 LANGUAGES CXX)

# Optional test building
option(BUILD_TESTS "Build tests" OFF)
if(BUILD_TESTS)
    enable_testing()
endif()

# Generate a compile_commands.json file for clang-tidy and other tools
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Set the application type for platform-specific executables
if(WIN32)
    set(EXECUTABLE_TYPE WIN32)
elseif(APPLE)
    set(EXECUTABLE_TYPE MACOSX_BUNDLE)
endif()

# Enable C++14
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Enable Qt's automatic tools
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find required Qt components
find_package(Qt6 QUIET COMPONENTS Core Gui Network Widgets Svg)
if(Qt6_FOUND)
    set(QT_VERSION_MAJOR 6)
    set(QT_VERSION ${Qt6_VERSION})
    # Find optional tools
    find_package(Qt6 QUIET COMPONENTS LinguistTools)
else()
    set(QT5_FIND_COMPONENTS Core Gui Network Widgets Svg)
    if(UNIX AND NOT APPLE)
        list(APPEND QT5_FIND_COMPONENTS X11Extras)
    endif()
    find_package(Qt5 REQUIRED COMPONENTS ${QT5_FIND_COMPONENTS})
    set(QT_VERSION_MAJOR 5)
    set(QT_VERSION ${Qt5_VERSION})
    # Find optional tools
    find_package(Qt5 QUIET COMPONENTS LinguistTools)
endif()

# Source files
set(PROJECT_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/openwith.cpp
    src/qvgraphicsview.cpp
    src/qvzoombar.cpp
    src/qvkdelook.cpp
    src/qvoverlaybuttons.cpp
    src/qvfullscreentoolbar.cpp
    src/qvsidepane.cpp
    src/qvexif.cpp
    src/qvwindowframe.cpp
    src/qvwindowplatform.cpp
    src/qvoptionsdialog.cpp
    src/qvapplication.cpp
    src/qvaboutdialog.cpp
    src/qvrenamedialog.cpp
    src/qvwelcomedialog.cpp
    src/qvinfodialog.cpp
    src/qvimagecore.cpp
    src/qvshortcutdialog.cpp
    src/actionmanager.cpp
    src/settingsmanager.cpp
    src/shortcutmanager.cpp
)

# Header files
set(PROJECT_HEADERS
    src/mainwindow.h
    src/openwith.h
    src/qvgraphicsview.h
    src/qvzoombar.h
    src/qvdecorationhost.h
    src/qvkdelook.h
    src/qvoverlaybuttons.h
    src/qvfullscreentoolbar.h
    src/qvsidepane.h
    src/qvexif.h
    src/qvwindowframe.h
    src/qvwindowplatform.h
    src/zoommath.h
    src/qvoptionsdialog.h
    src/qvapplication.h
    src/qvaboutdialog.h
    src/qvrenamedialog.h
    src/qvwelcomedialog.h
    src/qvinfodialog.h
    src/qvimagecore.h
    src/qvshortcutdialog.h
    src/actionmanager.h
    src/settingsmanager.h
    src/shortcutmanager.h
)

# UI form files
set(PROJECT_FORMS
    src/mainwindow.ui
    src/qvopenwithdialog.ui
    src/qvoptionsdialog.ui
    src/qvaboutdialog.ui
    src/qvwelcomedialog.ui
    src/qvinfodialog.ui
    src/qvshortcutdialog.ui
)

# Disables both manual and automatic checking for updates. On by default: the checker asks
# upstream qView's releases, which are not qtEog's.
option(QV_DISABLE_ONLINE_VERSION_CHECK "Disable online version check" ON)
if(NOT QV_DISABLE_ONLINE_VERSION_CHECK)
    list(APPEND PROJECT_SOURCES src/updatechecker.cpp)
    list(APPEND PROJECT_HEADERS src/updatechecker.h)
endif()

# Platform-specific sources
# Add source files required for each operating system.
if(WIN32)
    # For Windows, add Win32-specific functions and headers.
    option(NO_WIN32 "Build without Win32 API" OFF)
    if(NOT NO_WIN32)
        list(APPEND PROJECT_SOURCES src/qvwin32functions.cpp)
        list(APPEND PROJECT_HEADERS src/qvwin32functions.h)
    endif()
elseif(APPLE)
    # For macOS, add Cocoa-specific functions and headers.
    option(NO_COCOA "Build without Cocoa framework" OFF)
    if(NOT NO_COCOA)
        list(APPEND PROJECT_SOURCES src/qvcocoafunctions.mm)
        list(APPEND PROJECT_HEADERS src/qvcocoafunctions.h)
    endif()
elseif(UNIX AND NOT APPLE)
    # For Linux, add X11-specific functions and headers.
    option(NO_X11 "Build without X11" OFF)
    if(NOT NO_X11)
        list(APPEND PROJECT_SOURCES src/qvlinuxx11functions.cpp)
        list(APPEND PROJECT_HEADERS src/qvlinuxx11functions.h)
    endif()
endif()

# Add the executable and link Qt libraries
set(PROJECT_RESOURCES resources/resources.qrc)
if(WIN32)
    set(ICON_PATH_RAW "${CMAKE_CURRENT_SOURCE_DIR}/dist/win/qView.ico")
    string(REPLACE "\\" "\\\\" ICON_PATH "${ICON_PATH_RAW}")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/dist/win/qView.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/qView.rc"
    )
    list(APPEND PROJECT_RESOURCES "${CMAKE_CURRENT_BINARY_DIR}/qView.rc")
endif()
add_executable(${PROJECT_NAME} ${EXECUTABLE_TYPE} ${PROJECT_SOURCES} ${PROJECT_HEADERS} ${PROJECT_FORMS} ${PROJECT_RESOURCES})

target_link_libraries(${PROJECT_NAME} PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Svg)

# Set the executable name to lowercase on Linux
if(UNIX AND NOT APPLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "qteog")
endif()

# Add compile definitions based on options
if(QV_DISABLE_ONLINE_VERSION_CHECK)
    target_compile_definitions(${PROJECT_NAME} PRIVATE QV_DISABLE_ONLINE_VERSION_CHECK)
endif()

# Platform-specific configurations
# Apply settings, link libraries, and define properties for each platform.
if(WIN32)
    # Windows specific: link to Win32 libraries, set icon, and define as a Windows executable.
    if(NOT NO_WIN32)
        target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LOADED)
        set(PLATFORM_SPECIFIC_LIBS shell32 user32 ole32 shlwapi gdi32)
        target_link_libraries(${PROJECT_NAME} PRIVATE ${PLATFORM_SPECIFIC_LIBS})
    endif()
elseif(APPLE)
    # macOS specific: link to Cocoa framework and configure the app bundle.
    if(NOT NO_COCOA)
        target_compile_definitions(${PROJECT_NAME} PRIVATE COCOA_LOADED)
        set(PLATFORM_SPECIFIC_LIBS "-framework Cocoa")
        target_link_libraries(${PROJECT_NAME} PRIVATE ${PLATFORM_SPECIFIC_LIBS})
    endif()

    # Set the icon based on the Qt version, as per the Qt documentation.
    if(QT_VERSION_MAJOR LESS 6)
        set(MACOSX_BUNDLE_ICON_FILE "qView_legacy.icns")
    else()
        set(MACOSX_BUNDLE_ICON_FILE "qView.icns")
    endif()

    set(app_icon_macos "${CMAKE_CURRENT_SOURCE_DIR}/dist/mac/${MACOSX_BUNDLE_ICON_FILE}")
    set_source_files_properties(${app_icon_macos} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )
    target_sources(${PROJECT_NAME} PRIVATE ${app_icon_macos})

    # The Info.plist.in file contains placeholders that will be replaced by
    # CMake. We set MACOSX_ICON_FILENAME here so that configure_file can
    # substitute it in the plist.
    set(MACOSX_ICON_FILENAME ${MACOSX_BUNDLE_ICON_FILE})
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/dist/mac/Info.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        @ONLY
    )

    # Set bundle properties. MACOSX_BUNDLE_INFO_PLIST tells CMake to use our
    # generated Info.plist instead of the default one.
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
    )
elseif(UNIX AND NOT APPLE)
    if(NOT NO_X11)
        find_package(X11 REQUIRED)
        set(PLATFORM_SPECIFIC_LIBS ${X11_LIBRARIES})
        if(NOT Qt6_FOUND)
            list(APPEND PLATFORM_SPECIFIC_LIBS Qt5::X11Extras)
        endif()
        target_link_libraries(${PROJECT_NAME} PRIVATE ${PLATFORM_SPECIFIC_LIBS})
    endif()
endif()

# The frameless window's platform parts (src/qvwindowplatform.cpp), each optional: a missing one
# drops that feature only. Packages turn on QV_REQUIRE_WINDOW_FEATURES so that a missing build
# dependency fails the build instead.
option(QV_REQUIRE_WINDOW_FEATURES "Fail if the window menu (X11, Wayland) or shadow is off" OFF)
if(UNIX AND NOT APPLE)
    if(NOT NO_X11)
        target_compile_definitions(${PROJECT_NAME} PRIVATE QV_WINDOW_X11)
        message(STATUS "Window menu (X11): on")
    else()
        message(STATUS "Window menu (X11): off")
    endif()

    set(QV_WINDOW_WAYLAND_ON OFF)
    if(QT_VERSION_MAJOR EQUAL 6)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(QV_WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
            pkg_get_variable(QV_WAYLAND_PROTOCOLS wayland-protocols pkgdatadir)
        endif()
        find_program(QV_WAYLAND_SCANNER wayland-scanner)
        # Qt 6.10 and later find the private headers as their own component.
        if(NOT TARGET Qt6::GuiPrivate)
            find_package(Qt6 QUIET COMPONENTS GuiPrivate)
        endif()
        if(QV_WAYLAND_CLIENT_FOUND AND QV_WAYLAND_PROTOCOLS AND QV_WAYLAND_SCANNER
           AND TARGET Qt6::GuiPrivate)
            set(QV_XDG_SHELL_XML ${QV_WAYLAND_PROTOCOLS}/stable/xdg-shell/xdg-shell.xml)
            set(QV_XDG_SHELL_HEADER ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client-protocol.h)
            add_custom_command(OUTPUT ${QV_XDG_SHELL_HEADER}
                COMMAND ${QV_WAYLAND_SCANNER} client-header ${QV_XDG_SHELL_XML} ${QV_XDG_SHELL_HEADER}
                DEPENDS ${QV_XDG_SHELL_XML})
            target_sources(${PROJECT_NAME} PRIVATE ${QV_XDG_SHELL_HEADER})
            target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
            target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::QV_WAYLAND_CLIENT Qt6::GuiPrivate)
            target_compile_definitions(${PROJECT_NAME} PRIVATE QV_WINDOW_WAYLAND)
            set(QV_WINDOW_WAYLAND_ON ON)
        endif()
    endif()
    if(QV_WINDOW_WAYLAND_ON)
        message(STATUS "Window menu (Wayland): on (Qt 6.5 or later at run time)")
    else()
        message(STATUS "Window menu (Wayland): off (needs Qt 6, wayland-client, wayland-protocols, wayland-scanner, Qt6 GuiPrivate)")
    endif()

    find_package(KF${QT_VERSION_MAJOR}WindowSystem QUIET)
    if(TARGET KF${QT_VERSION_MAJOR}::WindowSystem)
        target_link_libraries(${PROJECT_NAME} PRIVATE KF${QT_VERSION_MAJOR}::WindowSystem)
        target_compile_definitions(${PROJECT_NAME} PRIVATE QV_WINDOW_SHADOW)
        message(STATUS "Window shadow (KF${QT_VERSION_MAJOR}WindowSystem): on")
    else()
        message(STATUS "Window shadow (KF${QT_VERSION_MAJOR}WindowSystem): off")
    endif()

    # The window decoration chosen in Plasma, drawn in the bar by its own plugin
    # (src/kdecoration). A module of its own, loaded at run time: KDecoration3's hosting
    # interface is private and tied to the Plasma version, so a module that no longer loads after
    # an update leaves qtEog running with its own buttons. Off in the Flatpak and AppImage,
    # which can't reach the host's decoration plugins.
    option(QV_DECORATION_MODULE "Build the module that hosts the Plasma window decoration" ON)
    set(QV_DECORATION_MODULE_ON OFF)
    if(QV_DECORATION_MODULE AND QT_VERSION_MAJOR EQUAL 6)
        find_package(KDecoration3 QUIET)
        find_package(KF6CoreAddons QUIET)
        if(TARGET KDecoration3::KDecoration3Private AND TARGET KF6::CoreAddons)
            include(GNUInstallDirs)
            add_library(qteog_kdecoration MODULE src/kdecoration/qvkdecorationhost.cpp src/qvdecorationhost.h)
            set_target_properties(qteog_kdecoration PROPERTIES
                PREFIX ""
                OUTPUT_NAME "qteog-kdecoration"
                AUTOMOC ON
                CXX_STANDARD 20
                CXX_STANDARD_REQUIRED ON)
            target_link_libraries(qteog_kdecoration PRIVATE Qt6::Widgets KDecoration3::KDecoration
                KDecoration3::KDecoration3Private KF6::CoreAddons)
            install(TARGETS qteog_kdecoration LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/qteog)
            target_compile_definitions(${PROJECT_NAME} PRIVATE
                "QV_DECORATION_MODULE_DIR=\"${CMAKE_INSTALL_FULL_LIBDIR}/qteog\"")
            set(QV_DECORATION_MODULE_ON ON)
        endif()
    endif()
    if(QV_DECORATION_MODULE_ON)
        message(STATUS "Window decoration module (KDecoration3): on")
    else()
        message(STATUS "Window decoration module (KDecoration3): off")
    endif()

    if(QV_REQUIRE_WINDOW_FEATURES)
        if(NO_X11 OR NOT QV_WINDOW_WAYLAND_ON OR NOT TARGET KF${QT_VERSION_MAJOR}::WindowSystem)
            message(FATAL_ERROR "QV_REQUIRE_WINDOW_FEATURES: a window feature above is off")
        endif()
        # Unless turned off on purpose (Flatpak, AppImage).
        if(QV_DECORATION_MODULE AND NOT QV_DECORATION_MODULE_ON)
            message(FATAL_ERROR "QV_REQUIRE_WINDOW_FEATURES: the window decoration module is off (needs KDecoration3 and KF6CoreAddons, or -DQV_DECORATION_MODULE=OFF)")
        endif()
        # The Wayland window menu is compiled only with Qt 6.5 or later.
        if(QT_VERSION VERSION_LESS 6.5)
            message(FATAL_ERROR "QV_REQUIRE_WINDOW_FEATURES: needs Qt 6.5 or later, found ${QT_VERSION}")
        endif()
    endif()
endif()

# Compile definitions
target_compile_definitions(${PROJECT_NAME} PRIVATE
    "VERSION=${PROJECT_VERSION}"
    QT_DEPRECATED_WARNINGS
    QT_NO_FOREACH
)

# Check for nightly builds, which are identified by the NIGHTLY preprocessor definition.
if(DEFINED NIGHTLY)
    message(STATUS "This is nightly ${NIGHTLY}")
    target_compile_definitions(${PROJECT_NAME} PRIVATE "NIGHTLY=\"${NIGHTLY}\"")
endif()

# Handle translations
if(Qt${QT_VERSION_MAJOR}LinguistTools_FOUND)
    message(STATUS "LinguistTools found, building translations.")
    file(GLOB TRANSLATIONS "i18n/qview_*.ts")
    if(QT_VERSION_MAJOR EQUAL 5)
        # For Qt5, use qt5_add_translation (not qt5_add_translations)
        qt5_add_translation(QM_FILES ${TRANSLATIONS})
        # Add the generated .qm files as resources or install them
        target_sources(${PROJECT_NAME} PRIVATE ${QM_FILES})
    else()
        # For Qt6, use qt_add_translations. From Qt 6.7 it defers itself to the end of the
        # directory unless told which targets hold the sources, and the deferred call breaks
        # when the build path has a space in it ("Folder/src/build" taken as a target).
        if(Qt6_VERSION VERSION_GREATER_EQUAL 6.7)
            qt_add_translations(${PROJECT_NAME} TS_FILES ${TRANSLATIONS}
                SOURCE_TARGETS ${PROJECT_NAME})
        else()
            qt_add_translations(${PROJECT_NAME} TS_FILES ${TRANSLATIONS})
        endif()
    endif()
else()
    message(STATUS "LinguistTools not found, skipping translations.")
endif()

# Installation rules
include(GNUInstallDirs)
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(FILES dist/linux/io.github.dusky_dev.qtEog.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(DIRECTORY dist/linux/hicolor/ DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/qteog)
install(FILES dist/linux/io.github.dusky_dev.qtEog.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

# Include tests if requested
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()
