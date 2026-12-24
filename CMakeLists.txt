cmake_minimum_required(VERSION 3.25)
project(tilidie LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL3 CONFIG REQUIRED)
find_package(Threads REQUIRED)
find_package(Vulkan REQUIRED)
find_package(vk-bootstrap CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_path(CGLTF_INCLUDE_DIR cgltf.h REQUIRED)
find_path(STB_INCLUDE_DIR stb_image.h PATH_SUFFIXES stb REQUIRED)

add_library(engine engine/core/jobs.cpp engine/assets/model.cpp engine/render/renderer.cpp)
target_include_directories(engine PUBLIC ${CMAKE_SOURCE_DIR})
target_include_directories(engine PRIVATE ${CGLTF_INCLUDE_DIR} ${STB_INCLUDE_DIR})
target_link_libraries(engine
    PUBLIC Threads::Threads
    PRIVATE SDL3::SDL3 Vulkan::Vulkan vk-bootstrap::vk-bootstrap)

add_executable(tilidie game/main.cpp game/settings.cpp game/world.cpp game/radiation.cpp
    game/torch_battery.cpp game/cold_exposure.cpp)
target_link_libraries(tilidie PRIVATE engine SDL3::SDL3 nlohmann_json::nlohmann_json)

find_program(GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)
set(VERTEX_SHADER "${CMAKE_CURRENT_BINARY_DIR}/cube.vert.spv")
set(FRAGMENT_SHADER "${CMAKE_CURRENT_BINARY_DIR}/cube.frag.spv")
set(UI_VERTEX_SHADER "${CMAKE_CURRENT_BINARY_DIR}/ui.vert.spv")
set(UI_FRAGMENT_SHADER "${CMAKE_CURRENT_BINARY_DIR}/ui.frag.spv")
set(MODEL_VERTEX_SHADER "${CMAKE_CURRENT_BINARY_DIR}/model.vert.spv")
set(MODEL_FRAGMENT_SHADER "${CMAKE_CURRENT_BINARY_DIR}/model.frag.spv")
set(SHADOW_CUBE_VERTEX_SHADER "${CMAKE_CURRENT_BINARY_DIR}/shadow_cube.vert.spv")
set(SHADOW_MODEL_VERTEX_SHADER "${CMAKE_CURRENT_BINARY_DIR}/shadow_model.vert.spv")
add_custom_command(
    OUTPUT "${VERTEX_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/cube.vert" -o "${VERTEX_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/cube.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${FRAGMENT_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/cube.frag" -o "${FRAGMENT_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/cube.frag"
    VERBATIM)
add_custom_command(
    OUTPUT "${UI_VERTEX_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/ui.vert" -o "${UI_VERTEX_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/ui.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${UI_FRAGMENT_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/ui.frag" -o "${UI_FRAGMENT_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/ui.frag"
    VERBATIM)
add_custom_command(
    OUTPUT "${MODEL_VERTEX_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/model.vert" -o "${MODEL_VERTEX_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/model.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${MODEL_FRAGMENT_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/model.frag" -o "${MODEL_FRAGMENT_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/model.frag"
    VERBATIM)
add_custom_command(
    OUTPUT "${SHADOW_CUBE_VERTEX_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/shadow_cube.vert" -o "${SHADOW_CUBE_VERTEX_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/shadow_cube.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${SHADOW_MODEL_VERTEX_SHADER}"
    COMMAND "${GLSLC_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/shaders/shadow_model.vert" -o "${SHADOW_MODEL_VERTEX_SHADER}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/shadow_model.vert"
    VERBATIM)
add_custom_target(tilidie_shaders DEPENDS
    "${VERTEX_SHADER}" "${FRAGMENT_SHADER}" "${UI_VERTEX_SHADER}" "${UI_FRAGMENT_SHADER}"
    "${MODEL_VERTEX_SHADER}" "${MODEL_FRAGMENT_SHADER}"
    "${SHADOW_CUBE_VERTEX_SHADER}" "${SHADOW_MODEL_VERTEX_SHADER}")
add_dependencies(tilidie tilidie_shaders)

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/assets/maps")
file(COPY "${CMAKE_SOURCE_DIR}/assets/models" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")
configure_file(
    "${CMAKE_SOURCE_DIR}/assets/maps/starting_area.json"
    "${CMAKE_CURRENT_BINARY_DIR}/assets/maps/starting_area.json"
    COPYONLY)

include(CTest)
if(BUILD_TESTING)
    add_executable(tilidie_world_tests tests/world_tests.cpp game/world.cpp)
    target_include_directories(tilidie_world_tests PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(tilidie_world_tests PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME world_tests COMMAND tilidie_world_tests)

    add_executable(tilidie_radiation_tests tests/radiation_tests.cpp game/radiation.cpp)
    target_include_directories(tilidie_radiation_tests PRIVATE ${CMAKE_SOURCE_DIR})
    add_test(NAME radiation_tests COMMAND tilidie_radiation_tests)

    add_executable(tilidie_torch_battery_tests tests/torch_battery_tests.cpp
        game/torch_battery.cpp)
    target_include_directories(tilidie_torch_battery_tests PRIVATE ${CMAKE_SOURCE_DIR})
    add_test(NAME torch_battery_tests COMMAND tilidie_torch_battery_tests)

    add_executable(tilidie_cold_exposure_tests tests/cold_exposure_tests.cpp
        game/cold_exposure.cpp)
    target_include_directories(tilidie_cold_exposure_tests PRIVATE ${CMAKE_SOURCE_DIR})
    add_test(NAME cold_exposure_tests COMMAND tilidie_cold_exposure_tests)

    add_executable(tilidie_settings_tests tests/settings_tests.cpp game/settings.cpp)
    target_include_directories(tilidie_settings_tests PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(tilidie_settings_tests PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME settings_tests COMMAND tilidie_settings_tests)

    add_executable(tilidie_asset_tests tests/asset_tests.cpp engine/assets/model.cpp)
    target_include_directories(tilidie_asset_tests PRIVATE
        ${CMAKE_SOURCE_DIR} ${CGLTF_INCLUDE_DIR} ${STB_INCLUDE_DIR})
    add_test(NAME asset_tests COMMAND tilidie_asset_tests)
endif()
