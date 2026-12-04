cmake_minimum_required(VERSION 3.16)
project(qtbug-preedit-before-text-object LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(preedit-repro main.cpp)
qt_add_qml_module(preedit-repro
    URI Repro
    QML_FILES Main.qml
)
target_link_libraries(preedit-repro PRIVATE Qt6::Gui Qt6::Quick)
