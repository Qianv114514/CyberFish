add_executable(cyberfish_unit_tests
    test_main.cpp
    math_tests.cpp
    random_tests.cpp
    world_tests.cpp
    boids_tests.cpp
    fish_state_tests.cpp
    food_tests.cpp
    feeding_tests.cpp
    flow_field_tests.cpp
    particle_tests.cpp
    flow_coupling_tests.cpp
    pic_flip_tests.cpp
    simulation_world_tests.cpp
    environment_tests.cpp
    tilt_input_tests.cpp
    habitat_tests.cpp
    esp_display_tests.cpp
)
target_link_libraries(cyberfish_unit_tests PRIVATE cyberfish_esp_display)
add_test(NAME cyberfish_unit_tests COMMAND cyberfish_unit_tests)
