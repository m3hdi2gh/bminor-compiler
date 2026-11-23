# Use the same ANSI fixture with each line ending. Capture stdout in a file
# because capturing it in a CMake variable normalizes line endings.
set(input "factorial-${ENDING}.bminor")
set(expected "factorial-${ENDING}.expected")
set(actual "factorial-${ENDING}.ansi")
configure_file("${CMAKE_CURRENT_LIST_DIR}/valid/factorial.bminor" "${input}"
    @ONLY NEWLINE_STYLE ${ENDING})
configure_file("${CMAKE_CURRENT_LIST_DIR}/expected/highlight_ansi_factorial.out" "${expected}"
    @ONLY NEWLINE_STYLE ${ENDING})

execute_process(COMMAND "${BMINOR}" --highlight=ansi "${input}"
    OUTPUT_FILE "${actual}" RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "bminor exited with ${status}")
endif()

execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${actual}" "${expected}"
    RESULT_VARIABLE difference)
if(NOT difference STREQUAL "0")
    message(FATAL_ERROR "ANSI stdout differs from the ${ENDING} fixture")
endif()
