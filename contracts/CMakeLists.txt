cmake_minimum_required(VERSION 3.18)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(CrescentContracts LANGUAGES CXX)
endif()

add_library(crescent_contracts INTERFACE)
add_library(crescent::contracts ALIAS crescent_contracts)
target_include_directories(crescent_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(crescent_contracts INTERFACE cxx_std_17)
