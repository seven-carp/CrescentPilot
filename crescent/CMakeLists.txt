add_library(crescent STATIC src/DefaultAssembly.cpp)
add_library(crescent::crescent ALIAS crescent)
target_link_libraries(crescent
    PUBLIC crescent::contracts
    PRIVATE crescent::cognition crescent::sense
)
