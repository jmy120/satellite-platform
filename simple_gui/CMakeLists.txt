cmake_minimum_required(VERSION 3.20)
project(simple_gui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set Qt6 path
set(Qt6_DIR "D:/Qt/6.10.2/msvc2022_64/lib/cmake/Qt6")

# Qt settings
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

if(NOT Qt6_FOUND)
    message(FATAL_ERROR "Qt6 not found. Please install Qt6.")
endif()

# Create executable
add_executable(simple_gui ../src/gui/main_simple.cpp)

# Link Qt libraries
target_link_libraries(simple_gui PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

# Include directories
target_include_directories(simple_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)