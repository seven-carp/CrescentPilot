# Clients must get C++17 from the header-only target, not from an engine.
get_target_property(contracts_type crescent::contracts TYPE)
get_target_property(contracts_features crescent::contracts INTERFACE_COMPILE_FEATURES)
if(NOT contracts_type STREQUAL "INTERFACE_LIBRARY" OR NOT "cxx_std_17" IN_LIST contracts_features)
    message(FATAL_ERROR "crescent::contracts must be a C++17 interface library")
endif()

# Use the real assembly with test-only factories, never the product or engines.
add_executable(contract_tests
    MessageHeader.cpp
    CognitionHeader.cpp
    SenseHeader.cpp
    ContractTests.cpp
    ../../crescent/src/DefaultAssembly.cpp
)
target_link_libraries(contract_tests PRIVATE crescent::contracts)
# Header probes must remain independent even if the parent enables unity builds.
set_target_properties(contract_tests PROPERTIES UNITY_BUILD OFF DISABLE_PRECOMPILE_HEADERS ON)
add_test(NAME contract_tests COMMAND contract_tests)
