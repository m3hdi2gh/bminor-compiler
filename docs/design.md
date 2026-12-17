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

All modules except `main.cpp` are compiled into the library `bminor_core`, which the
`bminor` program links. Only `main.cpp` writes to the screen: the AST printer and the
two writers write to a stream that they are given.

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
prints it at the end.

**Category list.** The highlighter returns a `std::vector<Category>` with one entry per
token, so the writers simply read `categories[i]` for `tokens[i]`.

## 4. Design decisions

### 4.1 Approach

- **D1. The lexer is a hand-written DFA.** A `switch` on the first character of a
  token chooses a group of states. It needs no library, gives full control over
  positions and error recovery, and is easy to explain and to change.
- **D2. The parser is recursive descent,** with one function for each grammar rule.
  It is the usual LL method named in the project statement, the code has the same
  shape as the grammar, and error recovery fits naturally into the functions. An LR
  parser would need a table generator such as yacc.
- **D3. One token of lookahead, except in one place.** Inside a block, an identifier
  followed by `:` begins a declaration; that is the only test that looks two tokens
  ahead (grammar.md, section 7).

### 4.2 Lexer

- **D4. A literal has no sign.** `-5` is `OP(-)` and `INT(5)`, and the parser builds
  the negation. With a signed literal, `x-1` would become `x` and `-1`.
- **D5. The limits of the language are checked by the lexer.** An integer literal must
  fit in a signed 64-bit integer, the type of `integer`, and an identifier or a string
  literal may have at most 256 characters (slides 5 and 9).
- **D6. `true` and `false` are `BOOL` tokens, and type names such as `integer` are
  keywords.** The course's token table lists Boolean literals separately, and the
  example on page 9 prints `KW(integer)`; the highlighter gives the type names their
  colour later, using the tree.
- **D7. Comments become `COMMENT` tokens.** The parser skips them, but the highlighter
  needs them, and every token keeps its offset, to print the source exactly.
- **D8. Lines and columns start at 1, and every character is one column,** as in the
  example on page 9, which reports `@` at 1:15. A tab is one column, and so is a
  multi-byte UTF-8 character: a Persian comment does not shift the columns of later
  tokens, and a stray Persian letter in the code is one `INVALID` token.
- **D9. A broken token keeps its category and is marked as malformed.** An
  unterminated string is still a `STRING` that ends at the end of its line, and an
  unterminated block comment is a `COMMENT` that runs to the end of the file, so the
  parser can read the rest of the statement normally. All cases are listed in
  lexical-spec.md, section 6.

### 4.3 Grammar and parser

- **D10. Operator precedence follows C.** Slide 11 says the precedence is similar to
  C, so `&&` is above `||`, and `<` `<=` `>` `>=` are above `==` `!=`, even though the
  slide's table puts each pair in one row (grammar.md, section 3).
- **D11. `^` and `=` group from the right, all other binary operators from the left.**
  Unary minus is above `^`, as in the slide's table, so `-2^2` is `(-2)^2`.
- **D12. `for` and `if` work as in C:** each of the three parts of a `for` may be
  empty, and an `else` belongs to the nearest `if` that has none yet.
- **D13. B-Minor has no while loop (slide 18).** `while` is only a reserved word: no
  grammar rule uses it, so a `while` in a program is a syntax error.
- **D14. Every node's location is the location of its first token,** as the project
  statement asks; for `a + b` that is the location of `a`. Parentheses only group, so
  they get no node, but a node that begins with one starts there: in `(1 + 2) * 3` the
  product starts at the parenthesis and the sum at `1`.
- **D15. One rule is checked by the parser,** because the grammar alone allows more:
  only a function name can be called. This error does not disturb parsing.

### 4.4 Error recovery

- **D16. The parser uses panic-mode recovery:**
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
- **D17. The parser has two limits:** nesting deeper than 200 levels, and more than
  1000 operators in one chain such as `1+1+...`. Beyond a limit, one error is
  reported and the rest of the file is skipped. Without limits, a very deep input
  would make the recursive functions overflow the call stack and crash the program.
- **D18. Errors are printed sorted by their position,** in the form
  `file:line:column: error: message`, after the normal output.

### 4.5 Highlighting and output

- **D19. Names are coloured by the kind of node they are in:** the name of a
  `FuncDecl` and the callee of a `CallExpr` are functions; the names of `VarDecl` and
  `Param` nodes and every `Identifier` are variables. From the tokens alone, `f` in
  `f(x)` looks the same as `x`; only the tree tells them apart, and looking at the next
  token instead would be a guess.
- **D20. `function` and `array` keep the keyword colour,** because Table 1 on page 14
  lists `function` among the keywords; `integer`, `boolean`, `char`, `string` and
  `void` get the type colour. Punctuation has no colour.
- **D21. Error colour (red underline)** goes to every malformed token and to the token
  at the position of each reported error.
- **D22. The writers copy the text between tokens from the source.** Removing the
  colour codes from the ANSI output, or the tags from the HTML, gives back the source
  text.
- **D23. The HTML output is one standalone page:** an embedded style sheet, one
  `<pre>` block, a `<span class="...">` per token, `&`, `<` and `>` escaped, and no
  JavaScript. A line break follows `<pre>`, because browsers drop the first one.
- **D24. Windows consoles show ANSI colours only after a console mode is switched on,**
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
