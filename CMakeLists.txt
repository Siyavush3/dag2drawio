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
option(DAG2DRAWIO_BUILD_GUI "Build the Windows GUI (Windows only)" ON)
option(DAG2DRAWIO_STATIC_RUNTIME "Link the C/C++ runtime statically (no redistributables needed)" ON)
option(DAG2DRAWIO_WIN_RESOURCES "Embed icon, manifest and version info on Windows" ON)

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
add_library(d2d_core STATIC
    src/core/app.cpp
    src/core/graph.cpp
    src/core/layout.cpp
    src/core/python.cpp
    src/core/render.cpp
    src/core/sql.cpp
    src/core/util.cpp)
target_include_directories(d2d_core PUBLIC src/core)
target_compile_definitions(d2d_core PRIVATE DAG2DRAWIO_VERSION="${PROJECT_VERSION}")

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
# Windows GUI
# ---------------------------------------------------------------------------
if(WIN32 AND DAG2DRAWIO_BUILD_GUI)
    add_executable(dag2drawio-gui WIN32 src/gui/win_main.cpp)
    target_link_libraries(dag2drawio-gui PRIVATE d2d_core comctl32 shell32 ole32 uuid comdlg32 gdi32 user32)
    d2d_static_runtime(dag2drawio-gui)
    if(MINGW)
        target_link_options(dag2drawio-gui PRIVATE -municode)
    endif()
    if(DAG2DRAWIO_WIN_RESOURCES)
        target_sources(dag2drawio-gui PRIVATE resources/gui.rc)
        target_include_directories(dag2drawio-gui PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated resources)
        if(MSVC)
            # The manifest comes from gui.rc.
            target_link_options(dag2drawio-gui PRIVATE /MANIFEST:NO)
        endif()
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
    install(TARGETS dag2drawio-gui RUNTIME DESTINATION bin)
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
