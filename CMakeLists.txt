cmake_minimum_required(VERSION 3.16)

project(dag2drawio
    VERSION 1.0.0
    DESCRIPTION "Document SQL lineage and Python DAGs (Airflow, Prefect, Dagster, dbt) as draw.io diagrams"
    HOMEPAGE_URL "https://github.com/Siyavush3/dag2drawio"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(DAG2DRAWIO_BUILD_TESTS "Build the unit tests" ON)
option(DAG2DRAWIO_BUILD_GUI "Build the desktop app (needs Qt 6, or Qt 5.15, with Widgets)" ON)
option(DAG2DRAWIO_STATIC_RUNTIME "Link the C/C++ runtime of the command line tool statically" ON)
option(DAG2DRAWIO_WIN_RESOURCES "Embed icon and version info on Windows" ON)
option(DAG2DRAWIO_DEPLOY_QT "Windows and macOS: copy the Qt libraries into the installed app (windeployqt / macdeployqt)" ON)

if(MSVC)
    if(DAG2DRAWIO_STATIC_RUNTIME)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    add_compile_options(/W4 /utf-8 /permissive- /EHsc /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Core library (no third party dependencies)
# ---------------------------------------------------------------------------
set(D2D_CORE_SOURCES
    src/core/app.cpp
    src/core/graph.cpp
    src/core/layout.cpp
    src/core/python.cpp
    src/core/render.cpp
    src/core/sql.cpp
    src/core/util.cpp)

function(d2d_add_core name)
    add_library(${name} STATIC ${D2D_CORE_SOURCES})
    target_include_directories(${name} PUBLIC src/core)
    target_compile_definitions(${name} PRIVATE DAG2DRAWIO_VERSION="${PROJECT_VERSION}")
endfunction()

d2d_add_core(d2d_core)

function(d2d_static_runtime target)
    if(DAG2DRAWIO_STATIC_RUNTIME AND NOT MSVC)
        if(MINGW)
            target_link_options(${target} PRIVATE -static)
        elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc)
        endif()
    endif()
endfunction()

configure_file(resources/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h @ONLY)

# ---------------------------------------------------------------------------
# Command line tool
# ---------------------------------------------------------------------------
add_executable(dag2drawio src/cli/main.cpp)
target_link_libraries(dag2drawio PRIVATE d2d_core)
d2d_static_runtime(dag2drawio)
if(WIN32)
    target_link_libraries(dag2drawio PRIVATE shell32)
    if(DAG2DRAWIO_WIN_RESOURCES)
        target_sources(dag2drawio PRIVATE resources/cli.rc)
        target_include_directories(dag2drawio PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated resources)
    endif()
endif()

# ---------------------------------------------------------------------------
# Desktop app (Qt Widgets). Skipped with a warning if Qt is not found.
# ---------------------------------------------------------------------------
if(DAG2DRAWIO_BUILD_GUI)
    find_package(QT NAMES Qt6 Qt5 COMPONENTS Widgets QUIET)
    if(QT_VERSION_MAJOR)
        find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
        if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Widgets_VERSION VERSION_LESS 5.15)
            message(FATAL_ERROR "The desktop app needs Qt 5.15 or Qt 6 (found ${Qt5Widgets_VERSION})")
        endif()
        message(STATUS "Desktop app: Qt ${QT_VERSION_MAJOR} (${QT_DIR})")
        # Qt 6.8 and older link the AGL framework on macOS, but the macOS 26 SDK
        # no longer has it and the app does not need it: drop it from the link.
        if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
            get_target_property(D2D_GL_LIBS WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
            if(D2D_GL_LIBS)
                list(FILTER D2D_GL_LIBS EXCLUDE REGEX "(^|[/ ])AGL(\\.framework)?$")
                set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${D2D_GL_LIBS}")
            endif()
        endif()
    else()
        message(WARNING "Qt Widgets was not found: only the command line tool is built. "
                        "Install Qt 6 (or 5.15) or pass -DDAG2DRAWIO_BUILD_GUI=OFF.")
    endif()
endif()

if(DAG2DRAWIO_BUILD_GUI AND QT_VERSION_MAJOR)
    # Qt is built with the DLL runtime of MSVC, so the app and its copy of the core use it too.
    if(MSVC AND DAG2DRAWIO_STATIC_RUNTIME)
        d2d_add_core(d2d_core_gui)
        set_property(TARGET d2d_core_gui PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        set(D2D_GUI_CORE d2d_core_gui)
    else()
        set(D2D_GUI_CORE d2d_core)
    endif()
    add_executable(dag2drawio-gui WIN32 MACOSX_BUNDLE
        src/gui/main.cpp
        src/gui/mainwindow.cpp
        src/gui/diagramview.cpp
        src/gui/i18n.cpp
        resources/gui.qrc)
    set_target_properties(dag2drawio-gui PROPERTIES
        AUTORCC ON
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
        MACOSX_BUNDLE_BUNDLE_NAME "dag2drawio"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.siyavush3.dag2drawio"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
    if(APPLE)
        set_target_properties(dag2drawio-gui PROPERTIES OUTPUT_NAME "dag2drawio")
    endif()
    target_link_libraries(dag2drawio-gui PRIVATE ${D2D_GUI_CORE} Qt::Widgets)
    if(MSVC AND QT_VERSION_MAJOR EQUAL 5)
        # Newer MSVC removed stdext functions that the Qt 5.15 headers use.
        target_compile_options(dag2drawio-gui PRIVATE "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/gui/qt5_msvc_compat.h")
    endif()
    target_include_directories(dag2drawio-gui PRIVATE src/gui)
    if(WIN32 AND DAG2DRAWIO_WIN_RESOURCES)
        target_sources(dag2drawio-gui PRIVATE resources/gui.rc)
        target_include_directories(dag2drawio-gui PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated resources)
    endif()
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(DAG2DRAWIO_BUILD_TESTS)
    enable_testing()
    add_executable(dag2drawio_tests tests/test_main.cpp)
    target_link_libraries(dag2drawio_tests PRIVATE d2d_core)
    add_test(NAME unit COMMAND dag2drawio_tests)
    add_test(NAME examples
             COMMAND dag2drawio ${CMAKE_CURRENT_SOURCE_DIR}/examples -o ${CMAKE_CURRENT_BINARY_DIR}/examples.drawio -q)
    add_test(NAME examples_split
             COMMAND dag2drawio --split -d TB ${CMAKE_CURRENT_SOURCE_DIR}/examples -o ${CMAKE_CURRENT_BINARY_DIR}/examples_split.drawio -q)
    add_test(NAME help COMMAND dag2drawio --help)
    add_test(NAME mode_sql
             COMMAND dag2drawio --sql-only ${CMAKE_CURRENT_SOURCE_DIR}/examples -o ${CMAKE_CURRENT_BINARY_DIR}/examples_sql.drawio -q)
    add_test(NAME mode_dag
             COMMAND dag2drawio --dag-only ${CMAKE_CURRENT_SOURCE_DIR}/examples -o ${CMAKE_CURRENT_BINARY_DIR}/examples_dag.drawio -q)
    if(TARGET dag2drawio-gui)
        # Builds all three kinds of diagrams in the app without showing a window.
        add_test(NAME gui_selftest
                 COMMAND dag2drawio-gui --self-test ${CMAKE_CURRENT_BINARY_DIR}/gui_selftest.drawio
                         ${CMAKE_CURRENT_SOURCE_DIR}/examples)
        set_tests_properties(gui_selftest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()

# ---------------------------------------------------------------------------
# Install and packages
# ---------------------------------------------------------------------------
if(WIN32)
    set(D2D_DOC_DIR .)
else()
    set(D2D_DOC_DIR share/doc/dag2drawio)
endif()
install(TARGETS dag2drawio RUNTIME DESTINATION bin)
if(TARGET dag2drawio-gui)
    install(TARGETS dag2drawio-gui RUNTIME DESTINATION bin BUNDLE DESTINATION .)
    if(WIN32 AND DAG2DRAWIO_DEPLOY_QT)
        # Copy the Qt libraries and plugins next to the app.
        get_target_property(D2D_QMAKE Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
        get_filename_component(D2D_QT_BIN "${D2D_QMAKE}" DIRECTORY)
        find_program(D2D_WINDEPLOYQT windeployqt HINTS "${D2D_QT_BIN}" NO_DEFAULT_PATH)
        if(D2D_WINDEPLOYQT)
            set(D2D_DEPLOY_ARGS --no-translations --no-system-d3d-compiler --no-opengl-sw --no-network)
            if(QT_VERSION_MAJOR EQUAL 6 AND Qt6_VERSION VERSION_GREATER_EQUAL 6.5)
                list(APPEND D2D_DEPLOY_ARGS --skip-plugin-types generic,networkinformation,tls)
            endif()
            if(MSVC)
                # The Visual C++ runtime is copied by InstallRequiredSystemLibraries below.
                list(APPEND D2D_DEPLOY_ARGS --no-compiler-runtime)
            endif()
            install(CODE "set(D2D_WINDEPLOYQT \"${D2D_WINDEPLOYQT}\")")
            install(CODE "set(D2D_DEPLOY_ARGS \"${D2D_DEPLOY_ARGS}\")")
            install(CODE "set(D2D_APP_NAME \"$<TARGET_FILE_NAME:dag2drawio-gui>\")")
            install(CODE [[
                set(_app "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/${D2D_APP_NAME}")
                message(STATUS "windeployqt: ${_app}")
                execute_process(COMMAND "${D2D_WINDEPLOYQT}" ${D2D_DEPLOY_ARGS} "${_app}"
                                RESULT_VARIABLE _rc OUTPUT_QUIET)
                if(NOT _rc EQUAL 0)
                    message(FATAL_ERROR "windeployqt failed: ${_rc}")
                endif()
            ]])
        else()
            message(WARNING "windeployqt was not found: install will not contain the Qt libraries")
        endif()
        if(MSVC)
            set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION bin)
            set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
            include(InstallRequiredSystemLibraries)
        endif()
    endif()
    if(APPLE AND DAG2DRAWIO_DEPLOY_QT)
        get_target_property(D2D_QMAKE Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
        get_filename_component(D2D_QT_BIN "${D2D_QMAKE}" DIRECTORY)
        find_program(D2D_MACDEPLOYQT macdeployqt HINTS "${D2D_QT_BIN}" NO_DEFAULT_PATH)
        if(D2D_MACDEPLOYQT)
            install(CODE "set(D2D_MACDEPLOYQT \"${D2D_MACDEPLOYQT}\")")
            install(CODE [[
                set(_app "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/dag2drawio.app")
                message(STATUS "macdeployqt: ${_app}")
                execute_process(COMMAND "${D2D_MACDEPLOYQT}" "${_app}" RESULT_VARIABLE _rc)
                if(NOT _rc EQUAL 0)
                    message(FATAL_ERROR "macdeployqt failed: ${_rc}")
                endif()
            ]])
        endif()
    endif()
    if(UNIX AND NOT APPLE)
        install(FILES resources/dag2drawio.desktop DESTINATION share/applications)
        install(FILES resources/app.png DESTINATION share/icons/hicolor/256x256/apps RENAME dag2drawio.png)
    endif()
endif()
install(FILES README.md README.ru.md LICENSE CHANGELOG.md DESTINATION ${D2D_DOC_DIR})
install(DIRECTORY examples DESTINATION ${D2D_DOC_DIR})

set(CPACK_PACKAGE_NAME "dag2drawio")
set(CPACK_PACKAGE_VENDOR "dag2drawio contributors")
set(CPACK_PACKAGE_CONTACT "dag2drawio contributors <noreply@github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "Documents SQL lineage and Python DAGs as draw.io diagrams.
 Reads Airflow, Prefect, Dagster and dbt projects and SQL scripts without running them,
 and writes editable draw.io diagrams. Includes a command line tool and a desktop app.")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
if(WIN32)
    set(CPACK_GENERATOR "ZIP")
elseif(APPLE)
    set(CPACK_GENERATOR "TGZ")
else()
    set(CPACK_GENERATOR "TGZ;DEB")
endif()
include(CPack)
