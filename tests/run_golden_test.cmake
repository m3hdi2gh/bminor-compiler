# Runs one golden test; see CMakeLists.txt in this folder.
# Input variables: BMINOR (the program), MODE, INPUT, and EXPECTED (the path
# of the expected files without the .out or .err extension).

execute_process(
    COMMAND ${BMINOR} ${MODE} ${INPUT}
    OUTPUT_VARIABLE actual_out
    ERROR_VARIABLE actual_err
    RESULT_VARIABLE exit_code
    ENCODING UTF8)

# A missing expected file stands for empty output.
function(read_expected file result)
    if(EXISTS ${file})
        file(READ ${file} text)
    else()
        set(text "")
    endif()
    set(${result} "${text}" PARENT_SCOPE)
endfunction()

read_expected(${EXPECTED}.out expected_out)
read_expected(${EXPECTED}.err expected_err)

# On Windows the program writes CR LF line endings; compare without them.
foreach(name actual_out actual_err expected_out expected_err)
    string(REPLACE "\r\n" "\n" ${name} "${${name}}")
endforeach()

if(NOT actual_out STREQUAL expected_out)
    message(FATAL_ERROR "standard output differs from ${EXPECTED}.out:\n${actual_out}")
endif()
if(NOT actual_err STREQUAL expected_err)
    message(FATAL_ERROR "error messages differ from ${EXPECTED}.err:\n${actual_err}")
endif()

# bminor exits with 1 when it reports errors and with 0 otherwise. Any
# other result means that it crashed.
if(expected_err STREQUAL "")
    set(expected_code 0)
else()
    set(expected_code 1)
endif()
if(NOT exit_code STREQUAL expected_code)
    message(FATAL_ERROR "exit code ${exit_code}, expected ${expected_code}")
endif()
