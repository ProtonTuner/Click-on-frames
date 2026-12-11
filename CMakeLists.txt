cmake_minimum_required(VERSION 3.21)
project(ClickOnFrames)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(${PROJECT_NAME} SHARED src/main.cpp)

include(${GEODE_SDK_PATH}/cmake/Geode.cmake)
