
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

option(PHONE_CONTACTS_BUILD_TESTS "Build Qt Test and register Python integration tests" OFF)
option(PHONE_CONTACTS_COVERAGE "Instrument project targets with GCC coverage" OFF)

set(qt_components Core Gui Widgets Concurrent Qml Quick QuickControls2 Network Sql)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS ${qt_components})
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS ${qt_components})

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

# OBJECT сохраняет и объект qrc без явного вызова Q_INIT_RESOURCE.
add_library(contacts_core OBJECT ${PHONE_CONTACTS_SOURCES})
target_include_directories(contacts_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
foreach(component IN LISTS qt_components)
    target_link_libraries(contacts_core PUBLIC Qt${QT_VERSION_MAJOR}::${component})
endforeach()

if(MSVC)
    target_compile_options(contacts_core PUBLIC /W4 /utf-8)
else()
    target_compile_options(contacts_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

if(PHONE_CONTACTS_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "PHONE_CONTACTS_COVERAGE requires GCC")
    endif()
    target_compile_options(contacts_core PUBLIC --coverage -O0 -g)
    target_link_options(contacts_core INTERFACE --coverage)
endif()

add_executable(phone_contacts src/main.cpp)
target_link_libraries(phone_contacts PRIVATE contacts_core)

if(PHONE_CONTACTS_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    add_subdirectory(tests)
endif()

find_program(DOXYGEN_EXECUTABLE doxygen)
if(DOXYGEN_EXECUTABLE)
    set(DOC_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/docs")
    configure_file(Doxyfile.in Doxyfile @ONLY)
    add_custom_target(docs
        COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Generating HTML documentation"
        VERBATIM)
endif()
