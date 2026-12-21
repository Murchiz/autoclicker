cmake_minimum_required(VERSION 3.25)

# sccache support
option(USE_SCCACHE "Use sccache to speed up recompilation" ON)
if(USE_SCCACHE)
    find_program(SCCACHE_PROGRAM sccache)
    if(SCCACHE_PROGRAM)
        message(STATUS "sccache found: ${SCCACHE_PROGRAM}")
        set(CMAKE_C_COMPILER_LAUNCHER ${SCCACHE_PROGRAM})
        set(CMAKE_CXX_COMPILER_LAUNCHER ${SCCACHE_PROGRAM})
    else()
        message(STATUS "sccache not found, building without compiler caching")
    endif()
endif()

project(autoclicker VERSION 1.0.0 LANGUAGES CXX)

if(MSVC AND USE_SCCACHE)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    string(REPLACE "/Zi" "/Z7" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/Zi" "/Z7" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Quick Qml Network)

set(UPDATE_MODULUS "" CACHE STRING "Base64 RSA-3072 public modulus for installed updates")
if(UPDATE_MODULUS AND NOT UPDATE_MODULUS MATCHES "^[A-Za-z0-9+/]+$")
    message(FATAL_ERROR "Invalid update key")
endif()

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

set(SOURCES
    src/main.cpp
    src/autoclickercontroller.cpp
    src/clicker.cpp
    src/keybinder.cpp
    src/models/clickprofile.cpp
    src/translationmanager.cpp
    src/updatemanager.cpp
    src/updatemanifest.cpp
)

set(HEADERS
    src/autoclickercontroller.h
    src/clicker.h
    src/keybinder.h
    src/models/clickprofile.h
    src/translationmanager.h
)

qt_add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})
target_compile_definitions(${PROJECT_NAME} PRIVATE
    APP_VERSION="${PROJECT_VERSION}" UPDATE_MODULUS="${UPDATE_MODULUS}")
file(WRITE "${CMAKE_BINARY_DIR}/app-version.txt" "${PROJECT_VERSION}")

qt_add_qml_module(${PROJECT_NAME}
    URI AutoClicker
    VERSION 1.0
    RESOURCE_PREFIX "/"
    QML_FILES
        qml/main.qml
        qml/ClickProfileItem.qml
        qml/IntervalField.qml
    SOURCES
        src/autoclickercontroller.h src/autoclickercontroller.cpp
        src/translationmanager.h src/translationmanager.cpp
        src/models/clickprofile.h src/models/clickprofile.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::Network
    bcrypt
    advapi32
    user32
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    WIN32_EXECUTABLE TRUE
)

install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_qml_app_script(
    TARGET ${PROJECT_NAME}
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    NO_COMPILER_RUNTIME
    NO_TRANSLATIONS
    DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-dxc-compiler
        --no-system-d3d-compiler --skip-plugin-types qmltooling
)

install(SCRIPT ${deploy_script})

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

