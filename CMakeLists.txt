cmake_minimum_required(VERSION 3.16)
project(minic_compiler_generator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8)
endif()

include(CTest)

# Dependencies first: parser uses both libraries, then the CLI links all three.
add_subdirectory(lexer)
add_subdirectory(parsergen)
add_subdirectory(parser)
add_subdirectory(integration)
