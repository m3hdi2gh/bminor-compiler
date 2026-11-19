#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "source_location.hpp"

// The token categories of docs/lexical-spec.md. The comments give the
// names that --tokens prints.
enum class TokenType {
    Keyword,     // KW
    Identifier,  // IDENT
    Integer,     // INT
    Boolean,     // BOOL
    Char,        // CHAR
    String,      // STRING
    Operator,    // OP
    Assign,      // ASSIGN
    LParen,      // LPAREN
    RParen,      // RPAREN
    LBrace,      // LBRACE
    RBrace,      // RBRACE
    LBracket,    // LBRACKET
    RBracket,    // RBRACKET
    Comma,       // COMMA
    Semicolon,   // SEMI
    Colon,       // COLON
    Comment,     // COMMENT
    Invalid,     // INVALID
    EndOfFile    // EOF
};

struct Token {
    TokenType type = TokenType::Invalid;
    std::string lexeme;      // the exact text of the token in the source
    SourceLocation loc;      // where the token starts
    std::size_t offset = 0;  // byte position of the first character
    bool malformed = false;  // the token has a lexical error

    // The decoded value of a literal.
    std::int64_t intValue = 0;  // Integer
    char charValue = 0;         // Char
    std::string stringValue;    // String, without quotes and with escapes resolved
};

// The name of a token type as --tokens prints it, such as "KW" or "SEMI".
const char* tokenTypeName(TokenType type);

// A token as --tokens prints it, without its location: KW(return), SEMI,
// INVALID('@').
std::string tokenToString(const Token& token);

// A character for an error message: '@' when it can be printed, otherwise
// its bytes in hexadecimal, such as 0x07.
std::string describeCharacter(const std::string& bytes);
