cmake_minimum_required(VERSION 3.22)
project(gnm CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(gnm SHARED
    src/main.cpp
    src/il2cpp.cpp
    src/unity.cpp
    src/text.cpp
    src/input.cpp
    src/frame.cpp
    src/net.cpp
    src/menu.cpp
    src/fly.cpp
    src/mod.cpp
)

target_compile_options(gnm PRIVATE -Wall -Wextra -O2 -fvisibility=hidden)
target_link_libraries(gnm PRIVATE log)
target_link_options(gnm PRIVATE
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/gnm.map
    -Wl,-z,max-page-size=16384
    -Wl,--strip-all
)
