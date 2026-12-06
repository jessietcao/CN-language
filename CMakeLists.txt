cmake_minimum_required(VERSION 3.16)
project(CN++ LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Core compiler code, shared by the executable and the tests
add_library(lang_core
    src/unicode.cpp
    src/lexer.cpp
    src/token.cpp
    src/ast.cpp
    src/parser.cpp
    src/sema.cpp
    src/compiler.cpp
)
# Headers live alongside the sources in src/, so that is the public include path.
target_include_directories(lang_core PUBLIC src)

add_executable(CN++ src/main.cpp)
target_link_libraries(CN++ PRIVATE lang_core)

enable_testing()
add_subdirectory(tests)