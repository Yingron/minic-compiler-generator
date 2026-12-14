cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(minic_lexer LANGUAGES CXX)
    include(CTest)
    if(MSVC)
        add_compile_options(/utf-8)
    endif()
endif()

add_library(minic_lexer STATIC
    src/rule_reader.cpp
    src/nfa.cpp
    src/dfa.cpp
    src/scanner.cpp
)
target_include_directories(minic_lexer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(minic_lexer PUBLIC cxx_std_17)

if(BUILD_TESTING)
    add_executable(minic_lexer_tests tests/rule_reader_tests.cpp)
    target_include_directories(minic_lexer_tests PRIVATE src)
    target_link_libraries(minic_lexer_tests PRIVATE minic_lexer)
    add_test(NAME minic_lexer COMMAND minic_lexer_tests)
    add_executable(minic_dfa_tests tests/dfa_tests.cpp)
    target_include_directories(minic_dfa_tests PRIVATE src)
    target_link_libraries(minic_dfa_tests PRIVATE minic_lexer)
    add_test(NAME minic_dfa COMMAND minic_dfa_tests)

    add_executable(minic_scanner_tests tests/scanner_tests.cpp)
    target_link_libraries(minic_scanner_tests PRIVATE minic_lexer)
    add_test(NAME minic_scanner COMMAND minic_scanner_tests)

    set_tests_properties(minic_lexer minic_dfa minic_scanner PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/rules"
        TIMEOUT 15
    )
endif()
