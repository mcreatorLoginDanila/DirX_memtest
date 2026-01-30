cmake_minimum_required(VERSION 3.15)
project(DirectXMemoryTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(DirectXMemoryTest main.cpp)

target_link_libraries(DirectXMemoryTest d3d11)

if(MINGW)
    target_link_libraries(DirectXMemoryTest dxgi uuid)
endif()