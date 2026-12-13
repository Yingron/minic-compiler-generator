set(parser_sources
    # Add parser implementation files here, e.g. src/parser.cpp.
)
if(NOT parser_sources)
    message(STATUS "Skipping minic_parser: no parser sources registered yet")
    return()
endif()

add_library(minic_parser STATIC ${parser_sources})
target_include_directories(minic_parser PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(minic_parser PUBLIC minic_lexer minic_parsergen)
