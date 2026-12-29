cmake_minimum_required(VERSION 3.18)
project(CrescentPilot LANGUAGES CXX)

option(CRESCENT_BUILD_PI "Build the Pi provider" ON)
option(CRESCENT_BUILD_SAMPLES "Build desktop sample applications" ON)

include(CTest)
add_subdirectory(contracts)

# Contract tests can run without either engine or the Pi provider.
if(BUILD_TESTING)
    add_subdirectory(tests/contracts)
endif()

if(CRESCENT_BUILD_PI)
    add_subdirectory(providers/agent/pi)
    if(CRESCENT_BUILD_SAMPLES)
        add_subdirectory(samples/cognition_cli)
    endif()
endif()
