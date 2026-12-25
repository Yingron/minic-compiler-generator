add_library(minic_ir STATIC ir/tac.cpp)
target_include_directories(minic_ir PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(minic_ir PUBLIC minic_parser)

add_executable(minic cli/main.cpp)
target_link_libraries(minic PRIVATE minic_ir minic_lexer minic_parsergen)
if(MINGW)
    target_link_options(minic PRIVATE -municode)
endif()

if(BUILD_TESTING)
    add_executable(minic_tac_tests tests/tac_tests.cpp)
    target_link_libraries(minic_tac_tests PRIVATE minic_ir)
    add_test(NAME minic_tac COMMAND minic_tac_tests)
    set_tests_properties(minic_tac PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

    find_program(MINIC_DOT_EXECUTABLE dot)
    foreach(suite success errors rules)
        add_test(NAME minic_cli_${suite}
            COMMAND "${CMAKE_COMMAND}"
                "-DCLI=$<TARGET_FILE:minic>"
                "-DROOT=${PROJECT_SOURCE_DIR}"
                "-DDOT=${MINIC_DOT_EXECUTABLE}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}.cmake")
    endforeach()
    set_tests_properties(minic_tac minic_cli_success minic_cli_errors minic_cli_rules PROPERTIES
        LABELS integration TIMEOUT 30)
endif()
