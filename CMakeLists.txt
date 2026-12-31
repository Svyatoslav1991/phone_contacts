
cmake_minimum_required(VERSION 3.16)

project(phone_contacts
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED
    COMPONENTS
        Core
        Gui
        Widgets
        Concurrent
        Qml
        Quick
        QuickControls2
        Network
        Sql
)

find_package(Qt${QT_VERSION_MAJOR} REQUIRED
    COMPONENTS
        Core
        Gui
        Widgets
        Concurrent
        Qml
        Quick
        QuickControls2
        Network
        Sql
)

if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Core_VERSION VERSION_LESS "5.15.2")
    message(FATAL_ERROR "Qt 5.15.2 or newer is required")
endif()

set(PHONE_CONTACTS_SOURCES
    resources/resources.qrc
    src/common/contact.h
    src/client/contactstablemodel.h
    src/client/contactstablemodel.cpp
    src/client/contactscontroller.h
    src/client/contactscontroller.cpp
    src/common/contactvalidator.h
    src/common/contactvalidator.cpp
    src/client/contactsproxymodel.h
    src/client/contactsproxymodel.cpp
    src/server/databasemanager.h
    src/server/databasemanager.cpp
    src/server/contactrepository.h
    src/server/contactrepository.cpp
    src/network/networkworker.h
    src/network/networkworker.cpp
    src/network/protocol.h
    src/network/protocol.cpp
    src/client/connectionstatus.h
    src/client/contactsxmlexporter.h
    src/client/contactsxmlexporter.cpp
)

set(PHONE_CONTACTS_LIBRARIES
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Concurrent
    Qt${QT_VERSION_MAJOR}::Qml
    Qt${QT_VERSION_MAJOR}::Quick
    Qt${QT_VERSION_MAJOR}::QuickControls2
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Sql
)

add_executable(phone_contacts src/main.cpp ${PHONE_CONTACTS_SOURCES})
target_link_libraries(phone_contacts PRIVATE ${PHONE_CONTACTS_LIBRARIES})
target_include_directories(phone_contacts PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(phone_contacts PRIVATE
        /W4
        /utf-8
    )
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(phone_contacts PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

message(STATUS "Qt major version: ${QT_VERSION_MAJOR}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")

option(PHONE_CONTACTS_BUILD_TESTS "Build Qt Test checks for contacts and QML" OFF)

if(PHONE_CONTACTS_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)

    add_executable(test_contacts tests/test_contacts.cpp ${PHONE_CONTACTS_SOURCES})
    target_include_directories(test_contacts PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_contacts PRIVATE
        ${PHONE_CONTACTS_LIBRARIES} Qt${QT_VERSION_MAJOR}::Test)
    if(MSVC)
        target_compile_options(test_contacts PRIVATE /utf-8)
    endif()

    add_test(NAME contacts COMMAND test_contacts)
    set_tests_properties(contacts PROPERTIES TIMEOUT 60 ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Fusion")
endif()