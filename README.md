# bminor

A compiler front end for the B-Minor language, written in C++17.
Course project for Principles of Compiler Design, Amirkabir University of Technology.

The project is built in three phases on the same code base:

1. **Phase 1 (in progress):** lexer, EBNF grammar, recursive-descent parser,
   abstract syntax tree, error recovery, and AST-based syntax highlighting
   with ANSI and HTML output.
2. **Phase 2:** semantic analysis (scopes, symbol table, type checking).
3. **Phase 3:** program analysis (control-flow graph, call graph, refactoring).

## Build

Requirements: a C++17 compiler and CMake 3.16 or newer.

```
cmake -S . -B build
cmake --build build
```

With MinGW on Windows, add `-G "MinGW Makefiles"` to the first command.

## Usage

```
bminor --tokens <file>                      print the token stream
bminor --ast <file>                         print the abstract syntax tree
bminor --highlight=ansi <file>              print the source with ANSI colours
bminor --highlight=html <file> -o out.html  write highlighted HTML
```

## Tests

After building, run the tests from the build folder:

```
cd build
ctest --output-on-failure
```

## Documentation

- [Lexical specification](docs/lexical-spec.md): token categories, regular expressions,
  matching rules, the lexer's DFA and lexical errors.
- [Grammar](docs/grammar.md): the EBNF grammar, operator precedence and the LL(1)
  analysis behind the parser.

## Layout

```
include/    header files, one per module
src/        implementation files and main.cpp
docs/       lexical specification, grammar, design notes
examples/   sample B-Minor programs
tests/      valid and invalid inputs with expected output
```
