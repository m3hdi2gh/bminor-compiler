cmake_minimum_required(VERSION 3.16)
project(bminor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Source files are listed one by one so that every new module
# shows up here as an explicit change.
add_executable(bminor
    src/main.cpp
    src/token.cpp
    src/diagnostics.cpp
    src/lexer.cpp
)

target_include_directories(bminor PRIVATE include)

if(MSVC)
    target_compile_options(bminor PRIVATE /W4)
else()
    target_compile_options(bminor PRIVATE -Wall -Wextra -Wpedantic)
endif()
