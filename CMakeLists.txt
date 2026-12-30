cmake_minimum_required(VERSION 3.18)
project(CrescentPilot LANGUAGES CXX)

option(CRESCENT_BUILD_PI "Build the Pi provider" ON)
option(CRESCENT_BUILD_SAMPLES "Build desktop sample applications" ON)

include(CTest)
add_subdirectory(contracts)

add_subdirectory(cognition)
add_subdirectory(sense)
add_subdirectory(crescent)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(CRESCENT_BUILD_SAMPLES)
    add_subdirectory(samples/crescent_cli)
endif()

if(CRESCENT_BUILD_PI)
    add_subdirectory(providers/agent/pi)
    if(CRESCENT_BUILD_SAMPLES)
        add_subdirectory(samples/cognition_cli)
    endif()
endif()
