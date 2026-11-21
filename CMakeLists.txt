cmake_minimum_required(VERSION 3.24)

project(StreetStats VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "StreetStats.asi is a Windows plugin and must be built on Windows.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "StreetStats.asi must be built for x64.")
endif()

add_library(streetstats_core STATIC
    src/core/DashboardController.cpp
    src/input/InputManager.cpp
    src/presentation/DashboardPresentation.cpp
)
target_include_directories(streetstats_core PUBLIC src)

add_library(StreetStats SHARED
    src/config/Config.cpp
    src/logging/Logger.cpp
    src/platform/LocalPaths.cpp
    src/plugin/Application.cpp
    src/plugin/Entry.cpp
)
target_include_directories(StreetStats PRIVATE src)
target_link_libraries(StreetStats PRIVATE streetstats_core)
target_compile_definitions(StreetStats PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
set_target_properties(StreetStats PROPERTIES
    OUTPUT_NAME "StreetStats"
    PREFIX ""
    SUFFIX ".asi"
)

if(MSVC)
    foreach(target streetstats_core StreetStats)
        target_compile_options(${target} PRIVATE /W4 /permissive- /EHsc)
    endforeach()
else()
    foreach(target streetstats_core StreetStats)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(StreetStatsCoreTests
        tests/CoreTests.cpp
        src/config/Config.cpp
        src/logging/Logger.cpp
        src/platform/LocalPaths.cpp
        src/plugin/Application.cpp
    )
    target_link_libraries(StreetStatsCoreTests PRIVATE streetstats_core)
    target_include_directories(StreetStatsCoreTests PRIVATE src)
    target_compile_definitions(StreetStatsCoreTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    if(MSVC)
        target_compile_options(StreetStatsCoreTests PRIVATE /W4 /permissive- /EHsc)
    else()
        target_compile_options(StreetStatsCoreTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME StreetStatsCoreTests COMMAND StreetStatsCoreTests)
endif()
