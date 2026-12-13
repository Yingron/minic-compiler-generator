cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(minic_parsergen LANGUAGES CXX)
    include(CTest)
endif()

add_library(minic_parsergen STATIC
    src/grammar.cpp
    src/parse_table.cpp
)
target_include_directories(minic_parsergen PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(minic_parsergen PUBLIC cxx_std_17)

if(BUILD_TESTING)
    add_executable(minic_parsergen_tests tests/parse_table_tests.cpp)
    target_link_libraries(minic_parsergen_tests PRIVATE minic_parsergen)
    add_test(NAME minic_parsergen COMMAND minic_parsergen_tests)
    set_tests_properties(minic_parsergen PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/grammar"
        TIMEOUT 15
    )
endif()
