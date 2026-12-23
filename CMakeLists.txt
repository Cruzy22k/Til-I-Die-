cmake_minimum_required(VERSION 3.25)
project(tilidie LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL3 CONFIG REQUIRED)
find_package(Threads REQUIRED)

add_library(engine engine/core/jobs.cpp)
target_include_directories(engine PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(engine PUBLIC Threads::Threads)

add_executable(tilidie game/main.cpp)
target_link_libraries(tilidie PRIVATE engine SDL3::SDL3)
