cmake_minimum_required(VERSION 3.16)

# 每次测试使用独立目录，可并行执行，两种配置互不影响。
string(RANDOM LENGTH 12 run)
set(work "${CMAKE_CURRENT_BINARY_DIR}/test-output/${run}")
file(MAKE_DIRECTORY "${work}")
set(lex "${ROOT}/lexer/rules/minic.lex")
set(grammar "${ROOT}/parsergen/grammar/minic.grammar")
set(examples "${ROOT}/integration/examples")
# Windows 上 file(WRITE) 会在 LF 前自动补 CR。
if(WIN32)
    set(crlf "\n")
else()
    set(crlf "\r\n")
endif()

function(invoke expected)
    execute_process(COMMAND "${CLI}" ${ARGN}
        WORKING_DIRECTORY "${work}"
        RESULT_VARIABLE status OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr
        ENCODING UTF-8 TIMEOUT 10)
    if(NOT "${status}" STREQUAL "${expected}")
        message(FATAL_ERROR "${ARGN} returned ${status}\n${stdout}\n${stderr}")
    endif()
    set(output "${stdout}" PARENT_SCOPE)
    set(err "${stderr}" PARENT_SCOPE)
endfunction()

function(compile_case name source expected)
    invoke("${expected}" --lex "${lex}" --grammar "${grammar}" --source "${source}" --out "${name}")
    set(output "${output}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
    set(out "${work}/${name}" PARENT_SCOPE)
endfunction()

function(expect_text text fragment)
    string(FIND "${text}" "${fragment}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Missing [${fragment}] in [${text}]")
    endif()
endfunction()

function(expect_file path expected)
    file(READ "${path}" actual)
    if(NOT "${actual}" STREQUAL "${expected}")
        message(FATAL_ERROR "${path}\nExpected [${expected}]\nGot [${actual}]")
    endif()
endfunction()
