# Unit tests for the lexer, written in C++.
add_executable(lexer_tests lexer_tests.cpp)
target_link_libraries(lexer_tests PRIVATE bminor_core)
add_test(NAME lexer_unit_tests COMMAND lexer_tests)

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
