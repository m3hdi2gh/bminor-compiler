# Checks that highlighted output on standard output keeps the line endings of
# the source; see CMakeLists.txt in this folder.
# Input variables: BMINOR (the program), FORMAT (ansi or html) and ENDING (LF
# or CRLF).

# A copy of the factorial example with the wanted line endings.
set(input "factorial-${FORMAT}-${ENDING}.bminor")
configure_file("${CMAKE_CURRENT_LIST_DIR}/valid/factorial.bminor" "${input}"
    @ONLY NEWLINE_STYLE ${ENDING})

# Standard output is captured in a file, because capturing it in a CMake
# variable normalizes line endings.
set(on_stdout "${FORMAT}-${ENDING}.stdout")
execute_process(COMMAND "${BMINOR}" --highlight=${FORMAT} "${input}"
    OUTPUT_FILE "${on_stdout}" RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "bminor exited with ${status}")
endif()

# -o writes the bytes as they are, so the two outputs must be the same.
set(in_file "${FORMAT}-${ENDING}.file")
execute_process(COMMAND "${BMINOR}" --highlight=${FORMAT} "${input}" -o "${in_file}"
    RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "bminor -o exited with ${status}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${on_stdout}" "${in_file}"
    RESULT_VARIABLE difference)
if(NOT difference STREQUAL "0")
    message(FATAL_ERROR "${FORMAT} output on stdout differs from the -o file")
endif()

# The ANSI output is also known byte for byte: it is the expected output of
# the golden test, with the line endings of the input.
if(FORMAT STREQUAL "ansi")
    set(expected "ansi-${ENDING}.expected")
    configure_file("${CMAKE_CURRENT_LIST_DIR}/expected/highlight_ansi_factorial.out"
        "${expected}" @ONLY NEWLINE_STYLE ${ENDING})
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${on_stdout}" "${expected}"
        RESULT_VARIABLE difference)
    if(NOT difference STREQUAL "0")
        message(FATAL_ERROR "ANSI stdout differs from the ${ENDING} fixture")
    endif()
endif()
