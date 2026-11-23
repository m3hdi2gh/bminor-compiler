# bminor Design

This document explains how the parts of `bminor` fit together, why the main data
structures were chosen, and every design decision together with its reason. The token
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

All modules except `main.cpp` are compiled into the library `bminor_core`, which both
the `bminor` program and the unit tests link. Only `main.cpp` writes to the screen:
the AST printer and the two writers write to a stream that they are given, which is
how the tests can check their output.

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

Decisions D1 to D22 were made while planning; the ones after D22 came up while
writing the code.

### 4.1 Approach

- **D1. The lexer is a hand-written DFA.** A `switch` on the first character of a
  token chooses a group of states. The project statement presents the lexer as a DFA
  built from regular expressions; writing it by hand needs no library, gives full
  control over positions and error recovery, and is easy to explain and to change.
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
- **D5. An integer literal must fit in a signed 64-bit integer**, the type of
  `integer`; a larger one is a lexical error.
- **D6. An identifier or a string literal may have at most 256 characters**, the limit
  on slides 5 and 9.
- **D7. `true` and `false` get their own category, `BOOL`,** because the course's token
  table lists Boolean literals separately.
- **D8. Type names such as `integer` are keywords for the lexer.** The example on page 9
  prints `KW(integer)`; the highlighter gives them the type colour later, using the tree.
- **D9. Comments become `COMMENT` tokens.** The parser skips them, but the highlighter
  needs them, and every token keeps its offset, to print the source exactly.
- **D10. An unterminated string ends at the end of its line** and is reported at its
  opening quote: a string cannot span lines, so the error stays on that line.
- **D11. An unterminated block comment runs to the end of the file** and is reported
  at its `/*`; there is no other place where it could end.
- **D12. A bad character literal is an error:** an empty one, one with more than one
  character, and one without its closing quote (lexical-spec.md, section 6).
- **D13. Lines and columns start at 1, and a tab is one column,** as in the example on
  page 9, which reports `@` at 1:15.
- **D21. A broken token keeps its category and is marked as malformed.** An
  unterminated string is still a `STRING`, so the parser reads the rest of the
  statement normally and one mistake gives one error.
- **D22. A UTF-8 character is one column, and outside comments and literals it is one
  `INVALID` token.** A Persian comment does not shift the columns of later tokens, and
  a stray Persian letter gives one error, not one per byte.

### 4.3 Grammar and parser

- **D14 and D15. Operator precedence follows C.** Slide 11 says the precedence is
  similar to C, so `&&` is above `||`, and `<` `<=` `>` `>=` are above `==` `!=`, even
  though the slide's table puts each pair in one row (grammar.md, section 3).
- **D16. `^` and `=` group from the right, all other binary operators from the left.**
- **D17. Unary minus is above `^`,** as in the slide's table, so `-2^2` is `(-2)^2`.
- **D18. Each of the three parts of a `for` may be empty,** as in C.
- **D19. An `else` belongs to the nearest `if`** that has none yet.
- **D20. B-Minor has no while loop (slide 18).** The parser reports a `while` once
  and then reads it like `for ( ; condition ; )`, so the code after it is parsed
  normally.
- **D23. Every node's location is the location of its first token,** as the project
  statement asks; for `a + b` that is the location of `a`. Parentheses only group, so
  they get no node, but a node that begins with one starts there: in `(1 + 2) * 3` the
  product starts at the parenthesis and the sum at `1`.
- **D24. Two rules are checked by the parser,** because the grammar alone allows
  more: only a variable or an array element can be assigned to, and only a function
  name can be called. These errors do not disturb parsing.

### 4.4 Error recovery

- **D25. The parser uses panic-mode recovery:**
  - the first error is reported, and later errors are not reported until the parser
    has recovered, because they are most often caused by the first one;
  - a missing token is treated as if it were there, so `if (a > 0 {` reports the
    missing `)` and still reads the block;
  - a missing expression becomes an `ErrorExpr`, and a missing type a `TypeNode` of kind
    `Error`, so a required part of a node is never null;
  - after each statement, the parser skips tokens to just after a `;` or `}`, or to a
    token that can begin a statement; after each top-level declaration, it skips to the
    next declaration;
  - an error right next to a token that the lexer already reported is not reported
    again, and an error that repeats the previous one exactly is reported only once.
- **D26. The parser has two limits:** nesting deeper than 200 levels, and more than
  1000 operators in one chain such as `1+1+...`. Beyond a limit, one error is
  reported and the rest of the file is skipped. Without limits, a hostile input could
  make the recursive functions overflow the call stack; C compilers have the same kind
  of limits, and real programs stay far below them.
- **D27. Errors are printed sorted by their position,** in the form
  `file:line:column: error: message`, after the normal output.

### 4.5 Highlighting and output

- **D28. Names are coloured by the kind of node they are in:** the name of a
  `FuncDecl` and the callee of a `CallExpr` are functions; the names of `VarDecl` and
  `Param` nodes and every `Identifier` are variables. From the tokens alone, `f` in
  `f(x)` looks the same as `x`; only the tree tells them apart, and looking at the next
  token instead would be a guess.
- **D29. `function` and `array` keep the keyword colour,** because Table 1 on page 14
  lists `function` among the keywords; `integer`, `boolean`, `char`, `string` and
  `void` get the type colour. Punctuation has no colour.
- **D30. Error colour (red underline)** goes to every malformed token and to the token
  at the position of each reported error.
- **D31. The writers copy the text between tokens from the source.** Removing the
  colour codes from the ANSI output, or the tags from the HTML, gives back the source
  byte for byte.
- **D32. The HTML output is one standalone page:** an embedded style sheet, one
  `<pre>` block, a `<span class="...">` per token, `&`, `<` and `>` escaped, and no
  JavaScript. A line break follows `<pre>`, because browsers drop the first one.
- **D33. Windows consoles show ANSI colours only after a console mode is switched on,**
  so `main.cpp` switches it on (inside `#ifdef _WIN32`); other systems need nothing.
- **D34. `-o` writes the highlighted output to a file;** without it the output goes to
  the screen.
- **D35. Highlighted output on standard output keeps the line endings of the source.**
  On Windows, standard output is in text mode, which writes every line feed as CR LF,
  so the CR LF of a Windows file would come out as CR CR LF. `main.cpp` switches it to
  binary mode for the two `--highlight` modes, as the `-o` file already is. `--tokens`
  and `--ast` print text that `bminor` makes itself, so they stay in text mode.

## 5. Testing

`ctest` runs all tests from the build folder.

- **Golden tests** run `bminor` on a file from `tests/valid` or `tests/invalid` and
  compare its output with `tests/expected/<name>.out`, its error messages with
  `<name>.err`, and its exit code with 0 or 1. They cover the two examples on page 9,
  the tree on page 12, the recovery example on page 13, the slide examples, every token
  kind, every lexical error, nine kinds of syntax errors, and both output formats.
- **Output tests** run both `--highlight` modes on a copy of the factorial example with
  LF and with CR LF line endings, and check that standard output is byte for byte the
  same as the `-o` file.
- **Unit tests** check properties that must hold for any input:
  - lexer: the examples of lexical-spec.md, literal values, and on 2000 random inputs,
    that the lexemes and the whitespace between them rebuild the source and that every
    token has the right line and column;
  - parser: valid programs give no errors; every cut-off prefix of them and 2000
    random inputs never crash, never leave a required part of a node null, and never
    report an error twice; the limits give exactly one error;
  - highlighter: function, variable and type colours, error marks, and that both
    writers keep the source text exactly.
- `.gitattributes` keeps the test files' line endings LF on every system, because the
  outputs are compared exactly.

## 6. Ready for Phases 2 and 3

- Every node has a `type` field, null for now, for the type checker of Phase 2.
- A new pass, such as building the symbol table or the control-flow graph, derives from
  `TreeWalker` and overrides only the nodes it needs.
- Names in the tree keep the position of their token, so the highlighter can later use
  the symbol table to colour names more precisely, as the project statement suggests.
- Semantic errors will go into the same `DiagnosticList`.
