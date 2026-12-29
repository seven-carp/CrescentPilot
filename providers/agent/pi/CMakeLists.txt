add_library(crescent_pi STATIC src/PiClient.cpp src/PiProcess.cpp)
add_library(crescent::pi ALIAS crescent_pi)
target_compile_features(crescent_pi PUBLIC cxx_std_17)
target_include_directories(crescent_pi PUBLIC include)

find_package(nlohmann_json 3.11 QUIET)
if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(crescent_pi PRIVATE nlohmann_json::nlohmann_json)
else()
    find_path(NLOHMANN_JSON_INCLUDE_DIR nlohmann/json.hpp
        PATHS "${CMAKE_SOURCE_DIR}/build/.tools/nlohmann_json/include"
        REQUIRED)
    target_include_directories(crescent_pi SYSTEM PRIVATE "${NLOHMANN_JSON_INCLUDE_DIR}")
endif()
