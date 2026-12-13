add_executable(CyberFishMarinePreview main.cpp scene.cpp view.cpp ../src/aquarium_view.cpp)
target_include_directories(CyberFishMarinePreview PRIVATE ../src)
target_compile_definitions(CyberFishMarinePreview PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(CyberFishMarinePreview PRIVATE
    cyberfish_ecosystem_presentation SDL2::SDL2-static windowscodecs ole32 gdi32)
# Share the existing asset bundle staged alongside CyberFish.
set_target_properties(CyberFishMarinePreview PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/..")
add_dependencies(CyberFishMarinePreview CyberFish)

if(CYBERFISH_BUILD_TESTS AND Python3_Interpreter_FOUND)
    add_test(NAME cyberfish_marine_preview_sessions
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_runtime.py"
                "$<TARGET_FILE:CyberFishMarinePreview>" "${CMAKE_CURRENT_BINARY_DIR}")
endif()
