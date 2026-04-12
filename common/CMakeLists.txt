set (SOURCE_FILES
        agent.cpp
        chat.cpp
        model.cpp
        sandbox.cpp
        tool.cpp
        unified_diff.cpp
)

set (HEADER_FILES
        include/tools/weather.hpp
        include/tools/file.hpp
        include/tools/patch.hpp
        include/unified_diff.h
        include/agent.h
        include/chat.h
        include/model.h
        include/sandbox.h
        include/tool.h
)

add_library(synthorcha_common
        ${SOURCE_FILES}
        ${HEADER_FILES}
)

target_include_directories(synthorcha_common PUBLIC ./include)

target_link_libraries(synthorcha_common PUBLIC llama)
target_include_directories(synthorcha_common PUBLIC
        ${CMAKE_SOURCE_DIR}/external/llama.cpp/include
)

include(FetchContent)
FetchContent_Declare(
       json
       URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
)
FetchContent_MakeAvailable(json)
target_link_libraries(synthorcha_common PUBLIC nlohmann_json::nlohmann_json)