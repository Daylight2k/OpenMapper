cmake_minimum_required(VERSION 3.25)
project(OpenMapper VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "OpenMapper 2.0 targets Windows 10/11 x64.")
endif()

option(OPENMAPPER_BUILD_TESTS "Build OpenMapper unit tests" ON)
option(OPENMAPPER_ENABLE_VIGEM "Build optional ViGEmBus user-mode client backend (behind IVirtualControllerBackend)" ON)

include(FetchContent)

# Prefer vcpkg packages if available; fallback cleanly to FetchContent for reproducible builds.
find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

find_package(spdlog CONFIG QUIET)
if(NOT spdlog_FOUND)
    FetchContent_Declare(
        spdlog
        URL https://github.com/gabime/spdlog/archive/refs/tags/v1.14.1.tar.gz
    )
    FetchContent_MakeAvailable(spdlog)
endif()

if(OPENMAPPER_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG QUIET)
    if(NOT GTest_FOUND)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        )
        FetchContent_MakeAvailable(googletest)
    endif()
endif()

if(OPENMAPPER_ENABLE_VIGEM)
    FetchContent_Declare(
        vigemclient
        URL https://github.com/nefarius/ViGEmClient/archive/refs/heads/master.tar.gz
    )
    FetchContent_GetProperties(vigemclient)
    if(NOT vigemclient_POPULATED)
        FetchContent_Populate(vigemclient)
    endif()
    add_library(vigem_client_static STATIC
        ${vigemclient_SOURCE_DIR}/src/ViGEmClient.cpp
    )
    target_include_directories(vigem_client_static
        PUBLIC
            ${vigemclient_SOURCE_DIR}/include
    )
    target_compile_definitions(vigem_client_static
        PUBLIC
            VIGEM_STATIC=1
    )
    target_link_libraries(vigem_client_static
        PUBLIC
            setupapi
    )
endif()

add_subdirectory(core)
add_subdirectory(apps/engine-host)
