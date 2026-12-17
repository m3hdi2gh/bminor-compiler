# Unit tests, written in C++.
add_executable(lexer_tests lexer_tests.cpp)
target_link_libraries(lexer_tests PRIVATE bminor_core)
add_test(NAME lexer_unit_tests COMMAND lexer_tests)

add_executable(parser_tests parser_tests.cpp)
target_link_libraries(parser_tests PRIVATE bminor_core)
add_test(NAME parser_unit_tests COMMAND parser_tests ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(highlighter_tests highlighter_tests.cpp)
target_link_libraries(highlighter_tests PRIVATE bminor_core)
add_test(NAME highlighter_unit_tests COMMAND highlighter_tests ${CMAKE_CURRENT_SOURCE_DIR})

# A test that runs longer than this has most likely hit an endless loop.
set_tests_properties(lexer_unit_tests parser_unit_tests highlighter_unit_tests
    PROPERTIES TIMEOUT 30)

# Golden tests: run bminor on one input file and compare what it prints with
# the files in expected/: <name>.out holds the expected standard output and
# <name>.err the expected error messages. A missing .err file means that no
# errors are expected.
function(add_golden_test name mode input)
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -D BMINOR=$<TARGET_FILE:bminor>
            -D MODE=${mode}
            -D INPUT=${input}
            -D EXPECTED=expected/${name}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_golden_test.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 30)
endfunction()

# The two examples on page 9 of the project statement.
add_golden_test(tokens_factorial --tokens valid/factorial.bminor)
add_golden_test(tokens_bad_char --tokens invalid/bad_char.bminor)

# Every kind of token, and every lexical error of docs/lexical-spec.md.
add_golden_test(tokens_all_kinds --tokens valid/all_tokens.bminor)
add_golden_test(tokens_lexical_errors --tokens invalid/lexical_errors.bminor)

# Syntax trees: the tree on page 12 of the project statement is part of
# ast_factorial; the others cover the slide examples, operator precedence
# and every kind of node.
add_golden_test(ast_factorial --ast valid/factorial.bminor)
add_golden_test(ast_slide_examples --ast valid/slide_examples.bminor)
add_golden_test(ast_precedence --ast valid/precedence.bminor)
add_golden_test(ast_all_kinds --ast valid/all_tokens.bminor)
add_golden_test(ast_empty --ast valid/empty.bminor)

# Recovery from syntax errors: the example on page 13 of the project
# statement, and a file with one error in each of its eight parts.
add_golden_test(ast_page13 --ast invalid/page13.bminor)
add_golden_test(ast_syntax_errors --ast invalid/syntax_errors.bminor)

# Highlighted output, in both formats, and with the errors underlined.
add_golden_test(highlight_ansi_factorial --highlight=ansi valid/factorial.bminor)
add_golden_test(highlight_html_factorial --highlight=html valid/factorial.bminor)
add_golden_test(highlight_ansi_errors --highlight=ansi invalid/syntax_errors.bminor)

# Highlighted output on standard output, byte for byte: the line endings of
# the source must be kept, for a file with LF and for one with CR LF.
foreach(format ansi html)
    foreach(ending LF CRLF)
        add_test(NAME highlight_${format}_stdout_${ending}
            COMMAND ${CMAKE_COMMAND}
                -D BMINOR=$<TARGET_FILE:bminor>
                -D FORMAT=${format}
                -D ENDING=${ending}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_stdout.cmake)
        set_tests_properties(highlight_${format}_stdout_${ending} PROPERTIES TIMEOUT 30)
    endforeach()
endforeach()
