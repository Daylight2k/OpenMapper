add_library(openmapper_core STATIC
    src/domain/types.cpp
    src/normalize/input_normalizer.cpp
    src/analog/stick_processor.cpp
    src/sensors/gyro_processor.cpp
    src/sensors/touchpad_processor.cpp
    src/input/xinput_adapter.cpp
    src/input/hid_adapter.cpp
    src/device/device_registry.cpp
    src/device/device_manager.cpp
    src/profile/profile.cpp
    src/activator/activator_engine.cpp
    src/layer/layer_manager.cpp
    src/macro_engine/macro_runner.cpp
    src/game_monitor/game_library.cpp
    src/game_monitor/auto_switch_coordinator.cpp
    src/game_monitor/foreground_monitor.cpp
    src/output/keyboard_mouse_output.cpp
    src/virtual_device/xbox360_report.cpp
    src/virtual_device/virtual_device_manager.cpp
    src/virtual_device/vigem_virtual_backend.cpp
    src/hidhide/hidhide_manager.cpp
    src/remap/mapping_engine.cpp
    src/ipc/named_pipe_server.cpp
    src/engine/core_engine.cpp
)

target_include_directories(openmapper_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(openmapper_core
    PUBLIC
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        xinput
        hid
        setupapi
        user32
        shell32
        gdi32
)

if(OPENMAPPER_ENABLE_VIGEM)
    target_link_libraries(openmapper_core PRIVATE vigem_client_static)
    target_compile_definitions(openmapper_core PRIVATE OPENMAPPER_HAS_VIGEM=1)
endif()

if(MSVC)
    target_compile_options(openmapper_core PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(openmapper_core PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

if(OPENMAPPER_BUILD_TESTS)
    add_executable(openmapper_tests
        tests/test_normalizer.cpp
        tests/test_analog.cpp
        tests/test_activators_layers.cpp
        tests/test_profile.cpp
        tests/test_mapping_engine.cpp
        tests/test_game_library_macro.cpp
        tests/test_m1_reliability.cpp
        tests/test_m2_virtual_xbox360.cpp
        tests/test_m3_advanced_mapping.cpp
        tests/test_m4_controller_compatibility.cpp
        tests/test_m5_analog_sensors.cpp
        tests/test_m6_profile_automation.cpp
        tests/test_advanced_button_mapping.cpp
    )

    target_link_libraries(openmapper_tests
        PRIVATE
            openmapper_core
            GTest::gtest_main
    )

    if(MSVC)
        target_compile_options(openmapper_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(openmapper_tests PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    endif()

    include(GoogleTest)
    gtest_discover_tests(openmapper_tests)
endif()
