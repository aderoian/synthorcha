add_library(synthorcha_common
        agent.h
        agent.cpp
        model.h
        model.cpp
)

target_include_directories(synthorcha_common PUBLIC .)

target_link_libraries(synthorcha_common PUBLIC llama)
target_include_directories(synthorcha_common PUBLIC ${llama_cpp_SOURCE_DIR}/include)