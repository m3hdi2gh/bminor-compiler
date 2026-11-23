# B-Minor Lexical Specification

This document describes the tokens of B-Minor as the `bminor` lexer reads them: the
token categories and their regular expressions, how one token is chosen when several
patterns match, how the lexer works, and what it does with invalid input.

The language rules come from the B-Minor reference (D. Thain, *Introduction to
Compilers and Language Design*, 2nd edition, Appendix B). Where the reference leaves a
detail open, this document states the choice and the reason for it.

## Contents

1. [Tokens](#1-tokens)
2. [Source text](#2-source-text)
3. [Token categories](#3-token-categories)
4. [Choosing between matches](#4-choosing-between-matches)
5. [How the lexer works](#5-how-the-lexer-works)
6. [Lexical errors](#6-lexical-errors)
7. [Examples](#7-examples)

## 1. Tokens

The lexer reads a source file and produces a list of tokens that ends with an `EOF`
token. Each token has these fields:

| Field | Meaning |
| --- | --- |
| Category | The kind of token, such as `KW`, `IDENT` or `OP` (section 3). |
| Lexeme | The exact text of the token in the source file, including quotes and backslashes. |
| Location | File name, line and column of the token's first character. Lines and columns start at 1. |
| Offset | Byte position of the first character in the file. The highlighter uses it to copy the source text exactly. |
| Value | For literals, the decoded value, for example the number of an `INT` or the text of a `STRING` without quotes and with escapes resolved. |
| Malformed | Set when the token has a lexical error (section 6). |

Whitespace produces no tokens. Comments produce `COMMENT` tokens: the parser skips
them, but the highlighter needs them to print the whole source.

## 2. Source text

- The lexer reads the file as bytes. In code, only ASCII characters have a meaning. Any
  other character outside a comment or a literal is an error (section 6).
- Space, tab, carriage return (CR) and line feed (LF) are whitespace. Whitespace
  separates tokens and is otherwise skipped.
- A new line starts after each LF, so files with LF and with CR LF line endings both
  work.
- Each character is one column, and so is a tab. A multi-byte UTF-8 character, such as
  a Persian letter in a comment, also counts as one column.

## 3. Token categories

### 3.1 Regular definitions

Each line below gives a name to a regular expression, and later lines use the earlier
names. The notation is the usual one: `|` means "or", `*` means zero or more, `+` one
or more, and `( )` groups. `[...]` is one character from a set or a range, and `[^...]`
is one character that is not in the set. A backslash makes an operator character stand
for itself, so `\+` is the plus sign and `\\` a backslash; `\n`, `\r` and `\t` are line
feed, carriage return and tab. Spaces only make the expressions easier to read, except
inside `[ ]`, where a space is the space character.

```
digit      = [0-9]
alpha      = [A-Za-z_]
alnum      = alpha | digit
escape     = \\ [^\r\n]

KW         = array | boolean | char | else | for | function | if
           | integer | print | return | string | void | while
BOOL       = true | false
IDENT      = alpha alnum*
INT        = digit+
CHAR       = ' ( [^'\\\r\n] | escape ) '
STRING     = " ( [^"\\\r\n] | escape )* "

OP         = \+\+ | -- | \+ | - | \* | / | % | \^
           | == | != | <= | >= | < | > | && | \|\| | !
ASSIGN     = =
LPAREN     = \(          RPAREN     = \)
LBRACE     = \{          RBRACE     = \}
LBRACKET   = \[          RBRACKET   = \]
COMMA      = ,           SEMI       = ;           COLON      = :

COMMENT    = // [^\r\n]*
           | /\* ( [^*] | \*+ [^*/] )* \*+ /
WHITESPACE = [ \t\r\n]+

INVALID    = any single character, used only when no pattern above matches
EOF        = the end of the input
```

Three limits are checked after a token is matched. They do not change where the token
ends; breaking one is an error (section 6):

- an `IDENT` is at most 256 characters long;
- an `INT` is at most 9223372036854775807 (2^63 - 1);
- the text of a `STRING` is at most 256 characters long after escapes are resolved, so
  `\n` counts as one character. Characters are counted like columns: a multi-byte UTF-8
  character counts as one.

### 3.2 The course's token table

| Category in the course table | Token category | Examples |
| --- | --- | --- |
| Keywords | `KW` | `array`, `if`, `return` |
| Identifiers | `IDENT` | `myVar`, `_count`, `x1` |
| Integer literals | `INT` | `42`, `0`, `123` |
| Boolean literals | `BOOL` | `true`, `false` |
| String literals | `STRING` | `"hello\n"` |
| Character literals | `CHAR` | `'a'`, `'\n'` |
| Operators | `OP`, `ASSIGN` | `+`, `<=`, `==`, `&&`, `=` |
| Delimiters | `LPAREN`, `RPAREN`, `LBRACE`, `RBRACE`, `LBRACKET`, `RBRACKET`, `COMMA`, `SEMI`, `COLON` | `(` `)` `{` `}` `[` `]` `,` `;` `:` |
| Single-line comments | `COMMENT` | `// text` |
| Block comments | `COMMENT` | `/* text */` |
| Whitespace | none, skipped | spaces, tabs, line breaks |
| Not in the table | `INVALID`, `EOF` | `@`, the end of the file |

The category names follow the token stream example in the project statement.
`bminor --tokens` prints each token in the same form, such as `KW(return)` or
`OP(<=)`, followed by its location. A line break inside a block comment is printed
as `\n`, so that every token takes one line, and a character that cannot be printed
is shown by its bytes, as in `INVALID(0x07)`.

### 3.3 Reserved words

B-Minor reserves 15 words: the 13 keywords of `KW` and the Boolean literals `true` and
`false`. They cannot be used as identifiers. Matching is case-sensitive, so `Return` is
an ordinary identifier.

- The type names `integer`, `boolean`, `char`, `string` and `void` are keywords like the
  others. The highlighter later colours them as types, using the syntax tree.
- `while` is reserved, but B-Minor has no while statement. The lexer returns
  `KW(while)`, and the parser reports the error.

### 3.4 Integer literals

An integer literal is a sequence of decimal digits. Leading zeros are allowed, so `007`
is 7.

The course table describes integer literals as decimal signed integers. The values are
signed, since a B-Minor integer is a signed 64-bit number, but the sign is not part of
the literal: `-5` is scanned as `OP(-)` followed by `INT(5)`, and the parser builds the
negation. If the sign were part of the literal, the longest-match rule would scan `x-1`
as `IDENT(x) INT(-1)` instead of a subtraction. The token stream example in the project
statement also scans `n - 1` as `OP(-) INT(1)`.

As a result, the smallest value, -9223372036854775808, cannot be written directly,
because 9223372036854775808 is out of range before the minus is applied. It can be
written as `-9223372036854775807 - 1`.

### 3.5 Character and string literals

A character literal is one character or one escape between single quotes. A string
literal is any number of them between double quotes, on one line. Both use the same
escapes:

| Escape | Meaning |
| --- | --- |
| `\n` | line feed (ASCII 10) |
| `\0` | null character (ASCII 0) |
| `\` followed by any other character | that character: `\\` is a backslash, `\'` a single quote, `\"` a double quote |

B-Minor has only these two special escapes, so `\t` is the letter `t`, not a tab.

The lexeme keeps the literal as it is written, and the value holds the decoded text. A
string cannot contain a line break. Inside a string, `//` and `/*` are ordinary text,
because patterns are only tried where a token starts.

### 3.6 Operators and delimiters

The operators are `+ - * / % ^ ++ -- ! < <= > >= == != && ||`. The assignment `=` has
its own category, `ASSIGN`, as in the project statement's example. A single `&` or `|`
is not a B-Minor operator.

The delimiters are `( ) { } [ ] , ; :`, and each one has its own category.

### 3.7 Comments

`//` starts a comment that runs to the end of the line; the line break is not part of
it. `/*` starts a comment that ends at the first `*/` after it.

The block comment pattern reads: `/*`, then any number of pieces, then one or more `*`
followed by `/`. A piece is either a character other than `*`, or one or more `*`
followed by a character other than `*` and `/`. A piece never contains `*/`, so the
comment ends at the first `*/`. Block comments therefore do not nest: in
`/* a /* b */ c */` the comment ends after `b */`, and `c */` is scanned as code.

## 4. Choosing between matches

At one position, more than one pattern can match. Two rules, in this order, decide
which token is produced.

### 4.1 Longest match

The lexer takes the longest piece of the remaining input that matches any pattern
(maximal munch). For example, `<=` is one token, `OP(<=)`, never `OP(<)` followed by
`ASSIGN`.

### 4.2 Priority

If several patterns match the same longest text, the pattern listed first in section
3.1 wins. In B-Minor this happens only for reserved words, which also match `IDENT`.
`KW` and `BOOL` come before `IDENT`, so `return` is `KW(return)`. Every other lexeme
matches only one pattern.

Priority only chooses between matches of the same length. It never makes a match
shorter: `returnx` is `IDENT(returnx)`, because the identifier match (7 characters) is
longer than the keyword match (6).

In the lexer, priority is a table lookup: a whole word is scanned with the identifier
pattern, and then the word is looked up among the 15 reserved words. The result is the
same as trying the keyword patterns first, and the automaton stays small (section 5).

### 4.3 Examples

| Input | Tokens | Rule |
| --- | --- | --- |
| `a<=b` | `IDENT(a) OP(<=) IDENT(b)` | longest match |
| `x==y` | `IDENT(x) OP(==) IDENT(y)` | longest match |
| `x&&y` | `IDENT(x) OP(&&) IDENT(y)` | longest match |
| `x=-1` | `IDENT(x) ASSIGN OP(-) INT(1)` | there is no `=-` operator, and the sign is an operator |
| `i+++j` | `IDENT(i) OP(++) OP(+) IDENT(j)` | longest match, from left to right |
| `x-1` | `IDENT(x) OP(-) INT(1)` | `-` is never part of a literal |
| `return` | `KW(return)` | priority |
| `returnx` | `IDENT(returnx)` | longest match comes before priority |
| `Return` | `IDENT(Return)` | reserved words are lower case |
| `true` | `BOOL(true)` | priority |
| `123abc` | `INT(123) IDENT(abc)` | each token is the longest match; the parser reports the error |
| `a//b` | `IDENT(a) COMMENT(//b)` | `//` is longer than `/` |
| `"a // b"` | `STRING("a // b")` | inside a string, `//` is text |
| `'\''` | `CHAR('\'')` | escaped quote |
| `/* a /* b */ c */` | `COMMENT(/* a /* b */) IDENT(c) OP(*) OP(/)` | comments do not nest |
| `a & b` | `IDENT(a) INVALID('&') IDENT(b)` | a single `&` is not a token |

## 5. How the lexer works

### 5.1 From regular expressions to a DFA

The project statement describes the standard way to build a lexer from regular
expressions:

1. **Thompson's construction** turns each pattern into an NFA. A new start state with
   epsilon moves to all of them joins them into one NFA.
2. The **subset construction** turns this NFA into a DFA. Each accepting state is
   labeled with the token it returns. After `return`, the DFA state contains the
   accepting states of both `KW` and `IDENT`, and it gets the label of the pattern
   listed first, `KW`. This is how the priority rule gets into the automaton.
3. **Hopcroft's algorithm** minimizes the DFA. States with different labels are never
   merged, because they return different tokens.
4. The **scanner** runs the DFA from the current position and remembers the last
   accepting state it passed. When no move is possible, the token ends at that state.
   This is the longest-match rule.

Tools such as lex and flex do these steps automatically. The project statement allows
a hand-written DFA, a regular expression library or a table-driven lexer; `bminor` uses
a hand-written DFA. A `switch` on the first character chooses a group of states, and
each group is a short loop (section 5.2). Written by hand, the DFA can track lines and
columns easily and recover from errors as section 6 describes, and it needs no library.
Two choices keep it small:

- Reserved words have no states of their own. A word is scanned with the identifier
  states and then looked up in the reserved-word table (section 4.2).
- For valid input, one character of lookahead is always enough, so the lexer never has
  to go back to an earlier accepting state. Invalid input is handled by the rules of
  section 6.

### 5.2 Transition tables

In these tables, **accept** ends the token. A character named in the table becomes part
of the token. "Anything else" also covers the end of the input, and on "anything else"
the character is left for the next token.

**Start state**

| Next character | Action |
| --- | --- |
| space, tab, CR, LF | skip it and stay in the start state |
| letter or `_` | go to Word |
| digit | go to Number |
| `'` | go to Char |
| `"` | go to String |
| `/` | go to Slash |
| `+` `-` `<` `>` `=` `!` `&` `\|` | continue in the operator pair table |
| `*` `%` `^` | accept `OP` |
| `(` `)` `{` `}` `[` `]` `,` `;` `:` | accept the delimiter |
| end of input | accept `EOF` |
| anything else | accept `INVALID` (error) |

**Words and numbers**

| State | Next character | Action |
| --- | --- | --- |
| Word | letter, digit or `_` | stay in Word |
| Word | anything else | accept: `KW` or `BOOL` if the word is reserved, otherwise `IDENT` |
| Number | digit | stay in Number |
| Number | anything else | accept `INT` |

**Operator pairs.** After the first character, the lexer looks at the next one.

| First | Second | If the second one matches | Otherwise |
| --- | --- | --- | --- |
| `+` | `+` | `OP(++)` | `OP(+)` |
| `-` | `-` | `OP(--)` | `OP(-)` |
| `<` | `=` | `OP(<=)` | `OP(<)` |
| `>` | `=` | `OP(>=)` | `OP(>)` |
| `=` | `=` | `OP(==)` | `ASSIGN` |
| `!` | `=` | `OP(!=)` | `OP(!)` |
| `&` | `&` | `OP(&&)` | `INVALID('&')` (error) |
| `\|` | `\|` | `OP(\|\|)` | `INVALID('\|')` (error) |

**Slash and comments**

| State | Next character | Action |
| --- | --- | --- |
| Slash | `/` | go to LineComment |
| Slash | `*` | go to BlockComment |
| Slash | anything else | accept `OP(/)` |
| LineComment | CR, LF or end of input | accept `COMMENT`; the line break stays outside |
| LineComment | anything else | stay in LineComment |
| BlockComment | `*` | go to Star |
| BlockComment | end of input | error: unterminated block comment |
| BlockComment | anything else | stay in BlockComment |
| Star | `/` | accept `COMMENT` |
| Star | `*` | stay in Star |
| Star | end of input | error: unterminated block comment |
| Star | anything else | go to BlockComment |

**Strings**

| State | Next character | Action |
| --- | --- | --- |
| String | `"` | accept `STRING` |
| String | `\` | go to StringEscape |
| String | CR, LF or end of input | error: unterminated string literal |
| String | anything else | stay in String |
| StringEscape | CR, LF or end of input | error: unterminated string literal |
| StringEscape | anything else | go to String |

**Characters**

| State | Next character | Action |
| --- | --- | --- |
| Char | `'` | error: empty character literal |
| Char | `\` | go to CharEscape |
| Char | CR, LF or end of input | error: missing closing quote |
| Char | anything else | go to CharEnd |
| CharEscape | CR, LF or end of input | error: missing closing quote |
| CharEscape | anything else | go to CharEnd |
| CharEnd | `'` | accept `CHAR` |
| CharEnd | anything else | error: more than one character, or missing closing quote (section 6) |

## 6. Lexical errors

The lexer never stops at an error. For each error it records an error message,
produces a token and continues. Error messages have the form

```
file:line:column: error: description
```

and point to the first character of the token that caused the error.

Two kinds of tokens carry errors:

- An **`INVALID`** token is a character that cannot start any token. The token is that
  one character; a multi-byte UTF-8 character counts as one.
- A **malformed** token started correctly but is broken, such as a string with no
  closing quote. It keeps its category (`STRING`, `CHAR`, `COMMENT`, `INT` or `IDENT`)
  and is marked malformed. The parser can still read the rest of the statement, so one
  mistake gives one error message instead of an extra syntax error.

The highlighter underlines both kinds in red.

| Problem | Example | Message | Token | Scanning continues |
| --- | --- | --- | --- | --- |
| Unknown character | `5@;` | `unexpected character '@'` | `INVALID('@')` | after the character |
| A single `&` or `\|` | `a & b` | `unexpected character '&' (did you mean '&&'?)` | `INVALID('&')` | after the character |
| Unterminated string | `"abc` and the line ends | `unterminated string literal` | `STRING` up to the end of the line | at the line break |
| String too long | 300 characters | `string literal longer than 256 characters` | `STRING` | after the closing quote |
| Empty character literal | `''` | `empty character literal` | `CHAR` | after the second quote |
| More than one character | `'ab'` | `character literal must contain one ASCII character or one escape` | `CHAR` up to the closing quote | after the closing quote |
| Missing closing quote | `'a;` | `missing closing quote in character literal` | `CHAR` with only `'a` | right after `'a` |
| Unterminated block comment | `/* abc` to the end of the file | `unterminated block comment` | `COMMENT` up to the end of the file | at the end of the file |
| Integer out of range | `9223372036854775808` | `integer literal out of range (maximum is 9223372036854775807)` | `INT` | after the digits |
| Identifier too long | 300 letters | `identifier longer than 256 characters` | `IDENT` | after the identifier |

Notes:

- If a character literal does not close right after its one character, the lexer looks
  for another `'` later on the same line. If there is one, the literal runs up to it
  (more than one character). If there is none, the literal ends after its one
  character, so in `x = 'a;` the `;` is still scanned as `SEMI`.
- An unterminated string ends at the end of its line, because a string cannot span
  lines. The line break is not part of the token.
- A character that cannot be printed, or is not ASCII, appears in messages as its byte
  values in hexadecimal, for example `unexpected character 0x07`.

## 7. Examples

### 7.1 A valid function

The example from the project statement:

```
factorial: function integer ( n: integer ) = {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}
```

Tokens, without locations:

```
IDENT(factorial) COLON KW(function) KW(integer) LPAREN IDENT(n) COLON
KW(integer) RPAREN ASSIGN LBRACE
KW(if) LPAREN IDENT(n) OP(<=) INT(1) RPAREN KW(return) INT(1) SEMI
KW(return) IDENT(n) OP(*) IDENT(factorial) LPAREN IDENT(n) OP(-) INT(1) RPAREN SEMI
RBRACE EOF
```

### 7.2 An invalid character

Also from the project statement:

```
x: integer = 5@;
y: integer = 10;
```

`@` cannot start any token. The lexer reports
`example.bminor:1:15: error: unexpected character '@'`, emits `INVALID('@')`, and
scans the rest normally:

```
IDENT(x) COLON KW(integer) ASSIGN INT(5) INVALID('@') SEMI
IDENT(y) COLON KW(integer) ASSIGN INT(10) SEMI
EOF
```
