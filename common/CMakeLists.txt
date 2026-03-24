add_library(synthorcha_common
        tools/weather.hpp
        agent.h
        agent.cpp
        chat.h
        chat.cpp
        model.h
        model.cpp
        tool.h
        tool.cpp
)

target_include_directories(synthorcha_common PUBLIC .)

target_link_libraries(synthorcha_common PUBLIC llama common)
target_include_directories(synthorcha_common PUBLIC
        ${CMAKE_SOURCE_DIR}/external/llama.cpp/include
)

#include(FetchContent)
#FetchContent_Declare(
#        json
#        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
#)
#FetchContent_MakeAvailable(json)
#target_link_libraries(synthorcha_common PUBLIC nlohmann_json::nlohmann_json)