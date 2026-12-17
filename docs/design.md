# bminor Design

This document explains how the parts of `bminor` fit together, why the main data
structures were chosen, and the main design decisions with their reasons. The token
rules are in [lexical-spec.md](lexical-spec.md) and the grammar is in
[grammar.md](grammar.md).

## Contents

1. [Pipeline](#1-pipeline)
2. [Modules](#2-modules)
3. [Data structures](#3-data-structures)
4. [Design decisions](#4-design-decisions)
5. [Testing](#5-testing)
6. [Ready for Phases 2 and 3](#6-ready-for-phases-2-and-3)

## 1. Pipeline

```
source file
    |   main.cpp reads the whole file into a string
    v
  Lexer  ------------------------------------>  tokens (comments included)
    |                                               |
    v                                               |
  Parser  -->  syntax tree (Program)                |
                    |                               |
                    v                               v
              Highlighter: walks the tree and gives every token a colour
                    |
                    v
              AnsiWriter or HtmlWriter: source text + colours --> output

DiagnosticList: every stage adds its errors here; main.cpp prints them at the end.
```

Data moves in one direction: each stage only reads what the stage before it produced.
`--tokens` stops after the lexer, `--ast` after the parser, and the two `--highlight`
modes run every stage.

An error never stops the pipeline. Each stage turns broken input into something the
next stage can still use: the lexer marks a broken token instead of dropping it, and
the parser puts an `ErrorExpr` where an expression is missing. So `--ast` and
`--highlight` produce their output even for a program with errors, and the exit code
tells whether there were any: 0 without errors, 1 with.

## 2. Modules

Each module has a header in `include/` and its code in `src/`.

| Module | Responsibility |
| --- | --- |
| `main.cpp` | command line, reading the file, running the stages, printing the errors |
| `source_location` | a position in a file: file name, line, column |
| `token` | the token categories, the `Token` struct, and the `--tokens` form of a token |
| `diagnostics` | `Diagnostic` (one error) and `DiagnosticList` (all of them) |
| `lexer` | the hand-written DFA that turns text into tokens |
| `ast` | the node classes of the syntax tree, `Visitor` and `TreeWalker` |
| `ast_printer` | the `--ast` output |
| `parser` | the recursive-descent parser with panic-mode error recovery |
| `highlighter` | a colour category for every token, decided with the syntax tree |
| `ansi_writer`, `html_writer` | the two output formats |

Only `main.cpp` writes to the screen: the AST printer and the two writers write to a
stream that they are given.

## 3. Data structures

**Token list.** The lexer returns a `std::vector<Token>`. The parser moves through it
by index and looks one or two tokens ahead, and the syntax tree refers to tokens by
their index (for example `Identifier::token`), so a vector with indexes is the
simplest choice. Every token keeps its byte offset in the file; the writers use it to
copy the text between tokens straight from the source.

**Keyword table.** A `std::unordered_set<std::string>` holds the 13 keywords. A word is
scanned with the identifier rules and then looked up in the set, which is how keywords
get priority over identifiers.

**Syntax tree.** There is one class for each kind of node, derived from `Node` through
`Expr`, `Stmt` and `Decl`, plus `TypeNode`. A node owns its children through
`std::unique_ptr`, and lists of children are `std::vector<std::unique_ptr<...>>`. So
deleting the `Program` frees the whole tree, with no leaks and no node freed twice.
The tree never needs links back to a parent, so single ownership is enough.

**Visitor and TreeWalker.** A pass over the tree, such as the printer or the
highlighter, is a `Visitor`: it has one `visit` function per kind of node, and
`node.accept(visitor)` calls the right one. A new pass therefore needs no change in
the node classes. `TreeWalker` is a visitor that visits every child, so a pass that
cares about a few kinds of nodes derives from it and overrides only those.

**DiagnosticList.** A list of errors, each with a location and a message. Every stage
adds to it and none of them stops or prints; `main.cpp` sorts the list by position and
prints it after the normal output.

**Category list.** The highlighter returns a `std::vector<Category>` with one entry per
token, so the writers simply read `categories[i]` for `tokens[i]`.

## 4. Design decisions

The choices about tokens (the hand-written DFA, signs, limits, columns, broken tokens)
are explained in [lexical-spec.md](lexical-spec.md), and the choices about the grammar
and the parser (recursive descent, precedence, lookahead, the dangling else, the one
rule that the parser checks) in [grammar.md](grammar.md). The decisions below are about
the rest of the program.

### 4.1 Tree and error recovery

- **D1. Every node's location is the location of its first token,** as the project
  statement asks; for `a + b` that is the location of `a`. Parentheses only group, so
  they get no node, but a node that begins with one starts there: in `(1 + 2) * 3` the
  product starts at the parenthesis and the sum at `1`.
- **D2. The parser uses panic-mode recovery:**
  - the first error is reported, and later errors are not reported until the parser
    has recovered, because they are most often caused by the first one;
  - a missing token is treated as if it were there, so `if (a > 0 {` reports the
    missing `)` and still reads the block;
  - a missing expression becomes an `ErrorExpr`, and a missing type a `TypeNode` of kind
    `Error`, so a required part of a node is never null;
  - after each statement, the parser skips tokens to just after a `;` or `}`, or to a
    token that can begin a statement; after each top-level declaration, it skips to the
    next declaration;
  - an error that repeats the previous one exactly is reported only once.
- **D3. The parser has two limits:** nesting deeper than 200 levels, and more than
  1000 operators in one chain such as `1+1+...`. Beyond a limit, one error is
  reported and the rest of the file is skipped. Without limits, a very deep input
  would make the recursive functions overflow the call stack and crash the program.

### 4.2 Highlighting and output

- **D4. Names are coloured by the kind of node they are in:** the name of a
  `FuncDecl` and the callee of a `CallExpr` are functions; the names of `VarDecl` and
  `Param` nodes and every `Identifier` are variables. From the tokens alone, `f` in
  `f(x)` looks the same as `x`; only the tree tells them apart, and looking at the next
  token instead would be a guess.
- **D5. `function` and `array` keep the keyword colour,** because Table 1 on page 14
  lists `function` among the keywords; `integer`, `boolean`, `char`, `string` and
  `void` get the type colour. Punctuation has no colour.
- **D6. Error colour (red underline)** goes to every malformed token and to the token
  at the position of each reported error.
- **D7. The writers copy the text between tokens from the source.** Removing the
  colour codes from the ANSI output, or the tags from the HTML, gives back the source
  text.
- **D8. The HTML output is one standalone page:** an embedded style sheet, one
  `<pre>` block, a `<span class="...">` per token, `&`, `<` and `>` escaped, and no
  JavaScript. A line break follows `<pre>`, because browsers drop the first one.
- **D9. Windows consoles show ANSI colours only after a console mode is switched on,**
  so `main.cpp` switches it on (inside `#ifdef _WIN32`); other systems need nothing.

## 5. Testing

`ctest` runs all tests from the build folder.

- **Golden tests** run `bminor` on a file from `tests/valid` or `tests/invalid` and
  compare its output with `tests/expected/<name>.out`, its error messages with
  `<name>.err`, and its exit code with 0 or 1. They cover the two examples on page 9,
  the tree on page 12, the recovery example on page 13, the slide examples, every token
  kind, every lexical error, eight kinds of syntax errors, and both output formats.
- `.gitattributes` keeps the test files' line endings LF on every system, because the
  outputs are compared exactly.

## 6. Ready for Phases 2 and 3

- Every node has a `type` field, null for now, for the type checker of Phase 2.
- A new pass, such as building the symbol table or the control-flow graph, derives from
  `TreeWalker` and overrides only the nodes it needs.
- Names in the tree keep the position of their token, so the highlighter can later use
  the symbol table to colour names more precisely, as the project statement suggests.
- Semantic errors will go into the same `DiagnosticList`.
