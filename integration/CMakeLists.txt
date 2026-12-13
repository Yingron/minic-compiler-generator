set(minic_sources
    # Add the CLI entry point and IR implementation here.
)
if(NOT minic_sources)
    message(STATUS "Skipping minic: no CLI sources registered yet")
elseif(NOT TARGET minic_parser)
    message(FATAL_ERROR "The minic CLI requires minic_parser. Register its sources in parser/CMakeLists.txt.")
else()
    add_executable(minic ${minic_sources})
    target_link_libraries(minic PRIVATE minic_lexer minic_parsergen minic_parser)
endif()
