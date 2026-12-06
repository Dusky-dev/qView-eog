# Tests for qView
# This CMakeLists.txt should be included by the parent project

# Find Qt Test component and other dependencies
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Core Gui Network Widgets Svg Test REQUIRED)

# Get the same source files as the main project
set(TEST_SOURCES
    ../src/mainwindow.cpp
    ../src/openwith.cpp
    ../src/qvgraphicsview.cpp
    ../src/qvzoombar.cpp
    ../src/qvkdelook.cpp
    ../src/qvoverlaybuttons.cpp
    ../src/qvfullscreentoolbar.cpp
    ../src/qvsidepane.cpp
    ../src/qvexif.cpp
    ../src/qvwindowframe.cpp
    ../src/qvwindowplatform.cpp
    ../src/qvoptionsdialog.cpp
    ../src/qvapplication.cpp
    ../src/qvaboutdialog.cpp
    ../src/qvrenamedialog.cpp
    ../src/qvwelcomedialog.cpp
    ../src/qvinfodialog.cpp
    ../src/qvimagecore.cpp
    ../src/qvshortcutdialog.cpp
    ../src/actionmanager.cpp
    ../src/settingsmanager.cpp
    ../src/shortcutmanager.cpp
)

# Add platform-specific sources
if(WIN32)
    if(NOT NO_WIN32)
        list(APPEND TEST_SOURCES ../src/qvwin32functions.cpp)
    endif()
elseif(APPLE)
    if(NOT NO_COCOA)
        list(APPEND TEST_SOURCES ../src/qvcocoafunctions.mm)
    endif()
elseif(UNIX AND NOT APPLE)
    if(NOT NO_X11)
        list(APPEND TEST_SOURCES ../src/qvlinuxx11functions.cpp)
    endif()
endif()

# Add updatechecker if enabled
if(NOT QV_DISABLE_ONLINE_VERSION_CHECK)
    list(APPEND TEST_SOURCES ../src/updatechecker.cpp)
endif()

# Builds one test executable from a test source plus the app sources
function(qv_add_test_executable target source)
    add_executable(${target} ${source} ${TEST_SOURCES})

    # Add include directory for source headers
    target_include_directories(${target} PRIVATE ../src)

    # Add Qt resources
    set(TEST_RESOURCES ../resources/resources.qrc)
    target_sources(${target} PRIVATE ${TEST_RESOURCES})

    # Link to Qt libraries
    target_link_libraries(${target} PRIVATE
        Qt${QT_VERSION_MAJOR}::Core 
        Qt${QT_VERSION_MAJOR}::Gui 
        Qt${QT_VERSION_MAJOR}::Network 
        Qt${QT_VERSION_MAJOR}::Widgets 
        Qt${QT_VERSION_MAJOR}::Svg 
        Qt${QT_VERSION_MAJOR}::Test
    )

    # Platform-specific libraries
    if(WIN32 AND NOT NO_WIN32)
        target_compile_definitions(${target} PRIVATE WIN32_LOADED)
    elseif(APPLE AND NOT NO_COCOA)
        target_compile_definitions(${target} PRIVATE COCOA_LOADED)
    endif()

    if(PLATFORM_SPECIFIC_LIBS)
        target_link_libraries(${target} PRIVATE ${PLATFORM_SPECIFIC_LIBS})
    endif()

    # Add compile definitions
    target_compile_definitions(${target} PRIVATE
        "VERSION=${PROJECT_VERSION}"
        QT_DEPRECATED_WARNINGS
        QT_NO_FOREACH
    )

    if(QV_DISABLE_ONLINE_VERSION_CHECK)
        target_compile_definitions(${target} PRIVATE QV_DISABLE_ONLINE_VERSION_CHECK)
    endif()

endfunction()

qv_add_test_executable(actionmanagertests tst_actionmanagertests.cpp)

# Performance bench: not run by ctest; run it by hand in Release builds
qv_add_test_executable(viewerbench bench_viewer.cpp)

qv_add_test_executable(viewbehaviourtests tst_viewbehaviour.cpp)
target_compile_definitions(viewbehaviourtests PRIVATE QV_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME ViewBehaviourTests COMMAND viewbehaviourtests)
# The window decoration module, when it is built: the test puts it beside itself to load it.
if(TARGET qteog_kdecoration)
    add_dependencies(viewbehaviourtests qteog_kdecoration)
    target_compile_definitions(viewbehaviourtests PRIVATE
        QV_TEST_DECORATION_MODULE="$<TARGET_FILE:qteog_kdecoration>")
endif()

# Add the test
add_test(NAME ActionManagerTests COMMAND actionmanagertests)

# Pure zoom arithmetic, no application needed
add_executable(zoommathtests tst_zoommath.cpp)
target_include_directories(zoommathtests PRIVATE ../src)
target_link_libraries(zoommathtests PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test)
add_test(NAME ZoomMathTests COMMAND zoommathtests)
