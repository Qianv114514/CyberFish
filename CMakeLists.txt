cmake_minimum_required(VERSION 3.25)
project(CyberFish LANGUAGES C CXX)

option(CYBERFISH_BUILD_DESKTOP "Build the SDL2 desktop simulator" ON)
option(CYBERFISH_BUILD_TESTS "Build native automated tests" ON)
option(CYBERFISH_BUILD_BENCHMARKS "Build desktop fluid benchmark tools" ON)
option(CYBERFISH_BUILD_ECOSYSTEM "Build the isolated Plan10 ecosystem mode" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(cyberfish_core
    shared/src/world.cpp
    shared/src/environment.cpp
    shared/src/habitat.cpp
    shared/src/tilt_input.cpp
    shared/src/fish_system.cpp
    shared/src/food.cpp
    shared/src/feeding.cpp
    shared/src/flow_field.cpp
    shared/src/particles.cpp
    shared/src/pic_flip_fluid.cpp
)
target_include_directories(cyberfish_core PUBLIC shared/include)

add_library(cyberfish_esp_display firmware/display/esp_aquarium.cpp)
target_include_directories(cyberfish_esp_display PUBLIC firmware/display)
target_link_libraries(cyberfish_esp_display PUBLIC cyberfish_core)

if(CYBERFISH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
endif()

if(CYBERFISH_BUILD_ECOSYSTEM)
    add_subdirectory(ecosystem)
endif()

if(CYBERFISH_BUILD_DESKTOP)
    add_subdirectory(desktop_sim)
endif()

if(CYBERFISH_BUILD_BENCHMARKS)
    add_executable(fluid_benchmark tools/fluid_benchmark.cpp)
    target_link_libraries(fluid_benchmark PRIVATE cyberfish_core)
    add_executable(esp_render_benchmark tools/esp_render_benchmark.cpp)
    target_link_libraries(esp_render_benchmark PRIVATE cyberfish_esp_display)
endif()
