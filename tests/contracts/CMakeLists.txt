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
    ../../crescent/src/DefaultAssembly.cpp
)
target_link_libraries(contract_checks PRIVATE crescent::contracts)
# Header probes must remain independent even if the parent enables unity builds.
set_target_properties(contract_checks PROPERTIES UNITY_BUILD OFF DISABLE_PRECOMPILE_HEADERS ON)
