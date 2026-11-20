#pragma once

#include <vector>

#include "ast.hpp"
#include "diagnostics.hpp"
#include "token.hpp"

// The colour categories of Table 1 on page 14 of the project statement, and
// Plain for punctuation, which the table leaves uncoloured.
enum class Category {
    Keyword,
    TypeName,
    Variable,
    Function,
    Number,
    Text,  // string and character literals
    Boolean,
    Operator,
    Comment,
    Error,
    Plain
};

// Gives every token a colour category; the result has one entry per token.
//
// Most categories follow from the token alone. An identifier, however, can
// name a function or a variable, and only the syntax tree tells which: from
// the tokens alone, f in "f(x)" looks the same as x. So the tree is walked
// and each name is coloured by the kind of node it belongs to. Tokens with a
// lexical error, and tokens where a syntax error was found, get Error.
std::vector<Category> classifyTokens(const std::vector<Token>& tokens, Program& program,
                                     const DiagnosticList& diagnostics);
