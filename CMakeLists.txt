cmake_minimum_required(VERSION 3.22)
project(obs-status-overlay VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_library(${PROJECT_NAME} MODULE
  src/plugin-main.cpp
  src/overlay.cpp
  src/overlay.hpp
  src/settings.cpp
  src/settings.hpp
  src/sound.cpp
  src/sound.hpp)

target_link_libraries(${PROJECT_NAME} PRIVATE
  OBS::libobs OBS::obs-frontend-api Qt6::Core Qt6::Widgets)

if(WIN32)
  target_link_libraries(${PROJECT_NAME} PRIVATE shell32 user32 winmm)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES PREFIX "")
