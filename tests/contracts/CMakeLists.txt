cmake_minimum_required(VERSION 3.18)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(CrescentContractTests LANGUAGES CXX)
    include(CTest)
    add_subdirectory(../../contracts contracts-build)
    if(NOT BUILD_TESTING)
        return()
    endif()
endif()

# Clients must get C++17 from the header-only target, not from an engine.
get_target_property(contracts_type crescent::contracts TYPE)
get_target_property(contracts_features crescent::contracts INTERFACE_COMPILE_FEATURES)
if(NOT contracts_type STREQUAL "INTERFACE_LIBRARY" OR NOT "cxx_std_17" IN_LIST contracts_features)
    message(FATAL_ERROR "crescent::contracts must be a C++17 interface library")
endif()

# Compile contract checks against the public headers alone, then link into the shared runner.
add_library(contract_checks OBJECT
    MessageHeader.cpp
    CognitionHeader.cpp
    SenseHeader.cpp
    ContractTests.cpp
)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    target_sources(contract_checks PRIVATE ../../crescent/src/DefaultAssembly.cpp)
    target_compile_definitions(contract_checks PRIVATE CRESCENT_CONTRACTS_ONLY)
    add_executable(crescent_tests ../TestMain.cpp)
    target_compile_definitions(crescent_tests PRIVATE CRESCENT_TEST_CONTRACTS)
    target_link_libraries(crescent_tests PRIVATE contract_checks crescent::contracts)
    add_test(NAME contract_tests COMMAND crescent_tests contracts)
    set_tests_properties(contract_tests PROPERTIES TIMEOUT 30)
endif()
target_link_libraries(contract_checks PRIVATE crescent::contracts)
# Header probes must remain independent even if the parent enables unity builds.
set_target_properties(contract_checks PROPERTIES UNITY_BUILD OFF DISABLE_PRECOMPILE_HEADERS ON)
