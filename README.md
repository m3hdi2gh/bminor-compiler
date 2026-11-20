# bminor

A compiler front end for the B-Minor language, written in C++17.
Course project for Principles of Compiler Design, Amirkabir University of Technology.

The project is built in three phases on the same code base:

1. **Phase 1 (this phase):** lexer, EBNF grammar, recursive-descent parser,
   abstract syntax tree, error recovery, and AST-based syntax highlighting
   with ANSI and HTML output.
2. **Phase 2:** semantic analysis (scopes, symbol table, type checking).
3. **Phase 3:** program analysis (control-flow graph, call graph, refactoring).

## Build

Requirements: a C++17 compiler and CMake 3.16 or newer. Only the standard library is
used. Tested with g++ 10.3 (MinGW-w64) on Windows.

```
cmake -S . -B build
cmake --build build
```

With MinGW on Windows, add `-G "MinGW Makefiles"` to the first command. The program is
`build/bminor`, or `build\bminor.exe` on Windows.

## Usage

```
bminor --tokens <file>                      print the token stream
bminor --ast <file>                         print the abstract syntax tree
bminor --highlight=ansi <file> [-o <out>]   print the source with ANSI colours
bminor --highlight=html <file> [-o <out>]   write the source as a standalone HTML page
bminor --help                               show the usage
```

`-o` writes the highlighted output to a file instead of the screen. Errors are printed
after the output, as `file:line:column: error: message`, and the exit code is 0 for a
file without errors and 1 otherwise. A file with errors is still processed: the tree and
the highlighted output cover everything that could be read.

### Examples

The tokens of `tests/valid/factorial.bminor`, the example on page 9 of the project
statement:

```
$ bminor --tokens tests/valid/factorial.bminor
IDENT(factorial) 1:1
COLON 1:10
KW(function) 1:12
KW(integer) 1:21
...
```

Its syntax tree; the last statement, `return n * factorial(n - 1);`, gives the tree on
page 12:

```
$ bminor --ast tests/valid/factorial.bminor
...
      stmts[1]: ReturnStmt(loc=3:5)
        value: BinaryExpr(op='*', loc=3:12)
          left: Identifier(name='n', loc=3:12)
          right: CallExpr(callee='factorial', loc=3:16)
            args[0]: BinaryExpr(op='-', loc=3:26)
              left: Identifier(name='n', loc=3:26)
              right: IntLiteral(value=1, loc=3:30)
```

A program with two syntax errors, the example on page 13:

```
$ bminor --ast tests/invalid/page13.bminor
...
tests/invalid/page13.bminor:1:14: error: expected expression, got ';'
tests/invalid/page13.bminor:5:5: error: missing ')' before '{'
```

The highlighted output of [examples/sample.bminor](examples/sample.bminor) in a terminal.
Function names and variables get different colours, which only the syntax tree can
tell apart. The HTML version is [examples/sample.html](examples/sample.html).

![ANSI output of examples/sample.bminor](examples/sample-ansi.png)

## Tests

After building, run all tests from the build folder:

```
cd build
ctest --output-on-failure
```

`tests/valid` and `tests/invalid` hold B-Minor programs, and `tests/expected` holds what
`bminor` must print for each of them. The unit tests (`tests/*_tests.cpp`) check the
lexer, the parser and the highlighter on many more inputs, random ones included.

## Documentation

- [Lexical specification](docs/lexical-spec.md): token categories, regular expressions,
  matching rules, the lexer's DFA and lexical errors.
- [Grammar](docs/grammar.md): the EBNF grammar, operator precedence and the LL(1)
  analysis behind the parser.
- [Design](docs/design.md): how the parts fit together, the data structures, and every
  design decision with its reason.

## Layout

```
include/    one header per module
src/        the modules and main.cpp
docs/       lexical specification, grammar and design
examples/   a sample program with its HTML and terminal output
tests/      valid and invalid programs, expected output and unit tests
```
