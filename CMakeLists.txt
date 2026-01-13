cmake_minimum_required(VERSION 3.16)

project(LawncareProsScheduler VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6 Widgets + Sql
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Sql)

qt_standard_project_setup()

qt_add_executable(LawncareProsScheduler
    main.cpp
    mainwindow.cpp
    mainwindow.h
)

set_target_properties(LawncareProsScheduler PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER com.lawncarepros.scheduler
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(LawncareProsScheduler PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Sql
)
