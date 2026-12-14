set(parser_sources
    src/ast.cpp
    src/parser.cpp
    src/dot_writer.cpp
)
if(NOT parser_sources)
    message(STATUS "Skipping minic_parser: no parser sources registered yet")
    return()
endif()

add_library(minic_parser STATIC ${parser_sources})
target_include_directories(minic_parser PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(minic_parser PUBLIC minic_lexer minic_parsergen)

if(BUILD_TESTING)
    add_executable(minic_parser_tests tests/parser_tests.cpp)
    target_link_libraries(minic_parser_tests PRIVATE minic_parser)
    add_test(NAME minic_parser COMMAND minic_parser_tests)
    set_tests_properties(minic_parser PROPERTIES TIMEOUT 15)
endif()
