cmake_minimum_required(VERSION 3.16)
project(bminor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# The compiler stages are a library, so that both the bminor program and
# the tests can use them. Source files are listed one by one so that every
# new module shows up here as an explicit change.
add_library(bminor_core STATIC
    src/token.cpp
    src/diagnostics.cpp
    src/lexer.cpp
    src/ast.cpp
    src/ast_printer.cpp
    src/parser.cpp
    src/highlighter.cpp
    src/ansi_writer.cpp
    src/html_writer.cpp
)
target_include_directories(bminor_core PUBLIC include)

add_executable(bminor src/main.cpp)
target_link_libraries(bminor PRIVATE bminor_core)

enable_testing()
add_subdirectory(tests)
