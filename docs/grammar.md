# B-Minor Grammar

This document gives the syntax of B-Minor in EBNF and shows that it fits the
recursive-descent parser of `bminor`. The terminals are the tokens of
[lexical-spec.md](lexical-spec.md); comments are dropped before parsing.

## Contents

1. [Notation](#1-notation)
2. [Grammar](#2-grammar)
3. [Operator precedence](#3-operator-precedence)
4. [Parsing strategy](#4-parsing-strategy)
5. [Removing left recursion](#5-removing-left-recursion)
6. [FIRST and FOLLOW](#6-first-and-follow)
7. [Special cases](#7-special-cases)
8. [Example derivation](#8-example-derivation)

## 1. Notation

The grammar uses the EBNF of Appendix 1 of the project statement:

- `name ⇐ ...` defines the rule `name`;
- `|` separates alternatives;
- `[ ... ]` is optional;
- `{ ... }` is repeated zero or more times.

Terminals are written in double quotes: `"if"` is the keyword `if` and `"{"` is a
left brace. Appendix 1 draws a box around a special character that stands for
itself; in plain text the quotes do the same job, so `"{"` is a brace and `{ }` is a
repetition. A quoted terminal matches the token with that text, so `"<="` is
`OP(<=)` and `"="` is `ASSIGN`. Names in capitals are token categories: `IDENT`,
`INT`, `BOOL`, `CHAR`, `STRING` and `EOF`.

Like Appendix 1, the notation has no parentheses for grouping. A group either gets
its own rule, as Appendix 1 does with its `tail` rule, or each alternative is
written out inside the repetition, as in `{ "+" multiplicative | "-" multiplicative }`.

## 2. Grammar

```
program        ⇐ { declaration } EOF

declaration    ⇐ IDENT ":" decl_rest
decl_rest      ⇐ function_type function_rest
                | value_type [ "=" initializer ] ";"
function_rest  ⇐ ";" | "=" block
initializer    ⇐ expression | array_init
array_init     ⇐ "{" initializer { "," initializer } "}"

type           ⇐ value_type | function_type
value_type     ⇐ "integer" | "boolean" | "char" | "string" | "void"
                | "array" "[" [ expression ] "]" type
function_type  ⇐ "function" type "(" [ params ] ")"
params         ⇐ param { "," param }
param          ⇐ IDENT ":" type

block          ⇐ "{" { statement } "}"
statement      ⇐ declaration | if_stmt | for_stmt | return_stmt
                | print_stmt | block | expr_stmt
if_stmt        ⇐ "if" "(" expression ")" statement [ "else" statement ]
for_stmt       ⇐ "for" "(" [ expression ] ";" [ expression ] ";" [ expression ] ")"
                  statement
return_stmt    ⇐ "return" [ expression ] ";"
print_stmt     ⇐ "print" [ expr_list ] ";"
expr_stmt      ⇐ expression ";"
expr_list      ⇐ expression { "," expression }

expression     ⇐ logical_or [ "=" expression ]
logical_or     ⇐ logical_and { "||" logical_and }
logical_and    ⇐ equality { "&&" equality }
equality       ⇐ relational { "==" relational | "!=" relational }
relational     ⇐ additive { "<" additive | "<=" additive | ">" additive | ">=" additive }
additive       ⇐ multiplicative { "+" multiplicative | "-" multiplicative }
multiplicative ⇐ exponent { "*" exponent | "/" exponent | "%" exponent }
exponent       ⇐ unary [ "^" exponent ]
unary          ⇐ "-" unary | "!" unary | postfix
postfix        ⇐ primary { "[" expression "]" | "(" [ expr_list ] ")" | "++" | "--" }
primary        ⇐ IDENT | INT | BOOL | CHAR | STRING | "(" expression ")"
```

Every example program of the slides can be derived from `program`: the
declarations of slides 7 and 10, the `print` statement of slide 19, `square`
(slide 20), `printarray` (slide 22), and `puts` and `main` (slide 23).

The grammar describes only the shape of a program. Rules such as "`void` is only a
return type", "a global initializer is a constant" and "functions do not nest" are
checked later, on the syntax tree. Two rules are simple enough for the parser to
check already: only a variable or an array element can stand left of `=`, and only
a function name can be called.

## 3. Operator precedence

Slide 11 lists the operators from the highest precedence to the lowest and says
that their meaning and precedence are similar to C. Its table puts `&&` and `||` in
one row, and the six comparisons in another. As in C, each of these two rows is
split into two levels here.

| Level | Operators | Rule | Associativity |
| --- | --- | --- | --- |
| 1 (highest) | `a[i]` `f(x)` `x++` `x--` | `postfix` | left to right |
| 2 | `-x` `!x` | `unary` | right to left |
| 3 | `^` | `exponent` | right |
| 4 | `*` `/` `%` | `multiplicative` | left |
| 5 | `+` `-` | `additive` | left |
| 6 | `<` `<=` `>` `>=` | `relational` | left |
| 7 | `==` `!=` | `equality` | left |
| 8 | `&&` | `logical_and` | left |
| 9 | `\|\|` | `logical_or` | left |
| 10 (lowest) | `=` | `expression` | right |

How the grammar produces this table:

- The rule of each level calls the rule of the next level, so a higher level binds
  tighter: `a + b * c` is `a + (b * c)`.
- A loop `{ }` makes an operator left-associative: `a - b - c` is `(a - b) - c`. A
  rule that calls itself on its right side makes it right-associative: `a ^ b ^ c`
  is `a ^ (b ^ c)`, and `a = b = c` is `a = (b = c)`.
- Unary minus is above `^` in the slide's table, so `-2^2` is `(-2)^2`, which is 4.
- As in C, `a || b && c` is `a || (b && c)`, and `a < b == c < d` is
  `(a < b) == (c < d)`.
- The slide puts `[ ]` and `f( )` one row above `++` and `--`. All four come after
  their operand, so one loop applies them from left to right: `a[i]++` is
  `(a[i])++`.

## 4. Parsing strategy

The parser is recursive descent, written by hand. It is LL(1) everywhere except in
one place, which needs a second token of lookahead (section 7). Each rule of
section 2 is one function. A function looks at the next token to choose an
alternative, calls the functions of the rules in it, and builds its part of the
syntax tree.

Why LL and not LR:

- The project statement allows both. An LR parser needs a table generator such as
  yacc or bison, while recursive descent is plain C++.
- The code has the same shape as the grammar, so it is easy to check against this
  document, to explain, and to change.
- Error messages and panic-mode recovery fit naturally into the rule functions.
- LR accepts more grammars, for example left-recursive ones, but B-Minor does not
  need that: after section 5, one token of lookahead is enough everywhere except
  in the first two cases of section 7.

## 5. Removing left recursion

A rule is left-recursive when it can begin with itself. The usual way to write a
left-associative operator is left-recursive:

```
additive ⇐ additive "+" multiplicative | multiplicative
```

A recursive-descent function for this rule would call itself before reading any
token, so it would never stop. The standard rewrite, `A ⇐ A a | b` into
`A ⇐ b A'` and `A' ⇐ | a A'` (the first alternative of `A'` is empty), gives:

```
additive      ⇐ multiplicative additive_rest
additive_rest ⇐ | "+" multiplicative additive_rest
```

In EBNF the repetition says the same thing in one rule:

```
additive ⇐ multiplicative { "+" multiplicative }
```

The function reads one `multiplicative` and then loops while the next token is
`+`. Each pass puts the tree built so far on the left of the new `+` node, so the
operator stays left-associative.

Every binary level in section 2 is written this way. No rule can begin with its
own name, directly or through other rules: each alternative begins with a terminal
or with a rule of a higher precedence level.

## 6. FIRST and FOLLOW

FIRST(x) is the set of tokens that can begin x; FOLLOW(x) is the set of tokens that
can come right after x. One token of lookahead is enough when the FIRST sets of
the alternatives at every choice are disjoint, and when the FIRST set of every
optional or repeated part is disjoint from what can follow it.

All expression rules, from `expression` down to `unary`, have the same FIRST set:

```
FIRST(expression) = { "-", "!", IDENT, INT, BOOL, CHAR, STRING, "(" }
```

Choices between alternatives:

| Rule | FIRST of each alternative |
| --- | --- |
| `statement` | `declaration`: IDENT; `if_stmt`: `if`; `for_stmt`: `for`; `return_stmt`: `return`; `print_stmt`: `print`; `block`: `{`; `expr_stmt`: FIRST(expression) |
| `decl_rest`, `type` | `function_type`: `function`; `value_type`: `integer` `boolean` `char` `string` `void` `array` |
| `function_rest` | `;` and `=` |
| `initializer` | `expression`: FIRST(expression); `array_init`: `{` |
| `unary` | `-`, `!`, and for `postfix`: IDENT INT BOOL CHAR STRING `(` |
| `primary` | one token for each alternative |

The only overlap is IDENT in `statement`, which section 7 resolves.

Optional and repeated parts:

| Part | Taken when the next token is | Tokens that can follow instead |
| --- | --- | --- |
| `[ expression ]` in `return_stmt`, `[ expr_list ]` in `print_stmt` | FIRST(expression) | `;` |
| the first two `[ expression ]` of `for_stmt` | FIRST(expression) | `;` |
| the third `[ expression ]` of `for_stmt` | FIRST(expression) | `)` |
| `[ expr_list ]` in a call, `[ params ]` | FIRST(expression), IDENT | `)` |
| `[ expression ]` in an array type | FIRST(expression) | `]` |
| `[ "=" initializer ]` in `decl_rest` | `=` | `;` |
| `[ "=" expression ]` in `expression` | `=` | `;` `,` `)` `]` `}` |
| `[ "^" exponent ]` and the binary loops | their own operators | operators of lower levels, `;` `,` `)` `]` `}` |
| the `postfix` loop | `[` `(` `++` `--` | operators, `;` `,` `)` `]` `}` |
| `{ statement }` in `block` | FIRST(statement) | `}` |
| `{ declaration }` in `program` | IDENT | EOF |
| `[ "else" statement ]` | `else` | `else` too: see section 7 |

## 7. Special cases

**Declaration or expression statement.** Inside a block, a statement that begins
with IDENT can be a declaration, `i: integer;`, or an expression, `i = 0;`. The
first token cannot decide, so the parser looks at the second one: `:` means a
declaration. After an identifier at the start of an expression, `:` never follows,
so this test is always right. It is the only place that needs two tokens of
lookahead: the grammar is LL(2) there and LL(1) everywhere else.

**Dangling else.** In `if (a) if (b) x = 1; else x = 2;` the `else` could belong to
either `if`, and the grammar allows both trees. FIRST and FOLLOW show the conflict:
`else` can begin the optional part, and it can also follow an `if_stmt` that is
the body of another `if`. The parser takes an `else` whenever it sees one, so each
`else` belongs to the nearest `if` that does not have one yet, as in C.

**Function body or array initializer.** After `=`, both a function body and an
array initializer begin with `{`. The grammar keeps them apart by the declared
type: after a `function_type` only `"=" block` can follow, and after a
`value_type` only an `initializer`. The parser has already chosen between the two
by the keyword `function` in `decl_rest`, so this is still an LL(1) choice.

Two more notes:

- `while` is a reserved word, but B-Minor has no while statement (slide 18), so no
  rule uses it. The parser reports that the statement does not exist, instead of a
  general syntax error.
- Slide 14 writes a parameter as `( char c )`, in C order. Slides 20 to 23 all use
  `name: type`, so the grammar follows them and treats slide 14 as a typo.

## 8. Example derivation

The derivation tree of `return n * factorial(n - 1);`, from the example in the
project statement. `a > b > c` stands for a chain of rules where each one derives
only the next.

```
statement
  return_stmt
    "return"
    expression > logical_or > logical_and > equality > relational > additive
      multiplicative
        exponent > unary > postfix > primary > IDENT(n)
        "*"
        exponent > unary > postfix
          primary > IDENT(factorial)
          "("
          expr_list > expression > logical_or > logical_and > equality > relational
            additive
              multiplicative > exponent > unary > postfix > primary > IDENT(n)
              "-"
              multiplicative > exponent > unary > postfix > primary > INT(1)
          ")"
    ";"
```

The tree shows the precedence at work: `*` is applied to `n` and to the call, and
the `-` stays inside the argument of the call.
