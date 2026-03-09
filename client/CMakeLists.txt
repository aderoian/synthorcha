add_executable(synthorcha_client
        main.cpp
)

target_link_libraries(synthorcha_client PRIVATE synthorcha_common)
target_include_directories(synthorcha_client PRIVATE .)