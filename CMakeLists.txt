cmake_minimum_required(VERSION 4.1)

project(synthorcha)

set(CMAKE_CXX_STANDARD 20)

set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_STATIC ON CACHE BOOL "" FORCE)

set(CMAKE_CUDA_COMPILER "/usr/local/cuda/bin/nvcc")
set(GGML_CUDA ON CACHE BOOL "" FORCE)
add_subdirectory(external/llama.cpp)

add_subdirectory(common)
add_subdirectory(client)
