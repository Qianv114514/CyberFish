include(FetchContent)

set(SDL_SHARED OFF CACHE BOOL "Build SDL2 shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL2 static library" FORCE)
set(SDL_TEST OFF CACHE BOOL "Build SDL2 test programs" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Build SDL2 test programs" FORCE)

FetchContent_Declare(
    SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.32.10
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE
)
FetchContent_MakeAvailable(SDL2)

add_executable(CyberFish WIN32
    src/main.cpp
    src/aquarium_view.cpp
)
target_link_libraries(CyberFish PRIVATE cyberfish_esp_display SDL2::SDL2-static Psapi windowscodecs ole32)
target_include_directories(CyberFish PRIVATE ${SDL2_SOURCE_DIR}/include ../ecosystem/src ../ecosystem/include ../shared/include)
target_compile_definitions(CyberFish PRIVATE SDL_MAIN_HANDLED)
if(CYBERFISH_BUILD_ECOSYSTEM)
    add_executable(CyberFishEcosystem ../ecosystem/src/desktop_main.cpp src/aquarium_view.cpp)
    target_compile_definitions(CyberFishEcosystem PRIVATE SDL_MAIN_HANDLED)
    target_include_directories(CyberFishEcosystem PRIVATE src)
    target_link_libraries(CyberFishEcosystem PRIVATE
        cyberfish_ecosystem_presentation cyberfish_ecosystem_store SDL2::SDL2-static Psapi windowscodecs ole32)
    add_dependencies(CyberFishEcosystem CyberFish)
    if(CYBERFISH_BUILD_TESTS)
        add_test(NAME cyberfish_ecosystem_desktop_smoke COMMAND CyberFishEcosystem
            --capture "${CMAKE_CURRENT_BINARY_DIR}/test-ecosystem.bmp" --frames 12 --scripted)
        add_test(NAME cyberfish_ecosystem_control_panel COMMAND CyberFishEcosystem --ui-test)
    endif()
endif()
add_custom_command(TARGET CyberFish POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:CyberFish>/assets"
    VERBATIM
)
if(CYBERFISH_BUILD_TESTS)
    add_test(NAME cyberfish_desktop_controls COMMAND CyberFish --smoke)
    add_test(NAME cyberfish_desktop_render COMMAND CyberFish --capture
        "${CMAKE_CURRENT_BINARY_DIR}/test-desktop.bmp")
    add_test(NAME cyberfish_esp_preview COMMAND CyberFish --esp-preview
        "${CMAKE_CURRENT_BINARY_DIR}/test-esp565.bmp")
    foreach(habitat freshwater marine)
        add_test(NAME cyberfish_desktop_${habitat} COMMAND CyberFish --capture
            "${CMAKE_CURRENT_BINARY_DIR}/test-desktop-${habitat}.bmp" 120 0.25 high ${habitat})
        add_test(NAME cyberfish_rgb565_${habitat} COMMAND CyberFish --esp-preview
            "${CMAKE_CURRENT_BINARY_DIR}/test-rgb565-${habitat}.bmp" 120 0.25 low ${habitat})
    endforeach()
    set(state_vectors "${CMAKE_CURRENT_BINARY_DIR}/test-state-vectors.csv")
    add_test(NAME cyberfish_state_vectors COMMAND CyberFish --state-vectors "${state_vectors}")
    set_tests_properties(cyberfish_state_vectors PROPERTIES FIXTURES_SETUP preview_states)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME cyberfish_check_state_vectors COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tools/verify_plan06_states.py" "${state_vectors}")
        set_tests_properties(cyberfish_check_state_vectors PROPERTIES FIXTURES_REQUIRED preview_states)
    endif()
endif()

if(WIN32 AND CYBERFISH_BUILD_ECOSYSTEM)
    add_subdirectory(marine_preview)
    option(CYBERFISH_LIVING_VIEW "Build the opt-in six-scene living aquarium" OFF)
    if(CYBERFISH_LIVING_VIEW)
        add_executable(cyberfish_living_packer ../tools/pack_prism_tour.cpp)
        target_link_libraries(cyberfish_living_packer PRIVATE gdiplus)
        file(GLOB living_assets CONFIGURE_DEPENDS
            ../assets/plants/*.png ../assets/backgrounds/*.png ../assets/habitats/ocean.png
            ../artifacts/pc-feeding-20261204-9d03ef14/plates/*.bmp
            ../artifacts/pc-feeding-20261204-9d03ef14/atlases/*-side.png)
        set(living_data "${CMAKE_CURRENT_BINARY_DIR}/tour_data.hpp")
        add_custom_command(OUTPUT "${living_data}" COMMAND cyberfish_living_packer "${living_data}"
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" DEPENDS cyberfish_living_packer ${living_assets})
        add_library(cyberfish_living_runtime STATIC ../firmware/arduino/tour_main.cpp
            ../firmware/display/esp_aquarium.cpp ../ecosystem/src/presentation.cpp "${living_data}")
        target_compile_definitions(cyberfish_living_runtime PUBLIC
            CYBERFISH_PRISM_CANDIDATE CYBERFISH_PRISM_MOTION CYBERFISH_PRISM_TOUR CYBERFISH_LIVING_DEMO)
        target_include_directories(cyberfish_living_runtime PUBLIC ../ecosystem/tests/prism
            ../firmware/arduino ../firmware/display "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(cyberfish_living_runtime PUBLIC cyberfish_ecosystem cyberfish_core)
        add_executable(CyberFishLiving WIN32 src/living.cpp)
        target_link_libraries(CyberFishLiving PRIVATE cyberfish_living_runtime gdi32 user32)
        if(MINGW)
            target_link_options(CyberFishLiving PRIVATE -static)
        endif()
        if(CYBERFISH_BUILD_TESTS)
            add_executable(cyberfish_living_view_test ../ecosystem/tests/prism/living_view.cpp)
            target_link_libraries(cyberfish_living_view_test PRIVATE cyberfish_living_runtime)
            add_test(NAME cyberfish_living_view COMMAND cyberfish_living_view_test)
            add_executable(cyberfish_creek_render_test ../ecosystem/tests/prism/creek_render.cpp)
            target_link_libraries(cyberfish_creek_render_test PRIVATE cyberfish_living_runtime gdiplus)
            add_test(NAME cyberfish_creek_render COMMAND cyberfish_creek_render_test)
        endif()
    endif()
endif()
