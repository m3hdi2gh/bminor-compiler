#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "diagnostics.hpp"
#include "token.hpp"

// Turns source text into tokens as docs/lexical-spec.md describes. The lexer
// is a hand-written DFA: scanToken() looks at the first character of a token
// and calls the function for that group of states.
//
// The lexer never stops at an error. It adds the error to the DiagnosticList,
// marks the token as malformed and goes on with the next token.
class Lexer {
public:
    Lexer(std::string fileName, std::string source, DiagnosticList& diagnostics);

    // All tokens of the source, comments included. The last one is EndOfFile.
    std::vector<Token> tokenize();

private:
    Token scanToken();
    Token scanWord();
    Token scanNumber();
    Token scanString();
    Token scanChar();
    Token scanLineComment();
    Token scanBlockComment();
    Token scanInvalid();
    std::size_t findClosingQuote() const;

    // Reading helpers. peek() returns '\0' past the end of the source.
    bool atEnd() const;
    char peek() const;
    char advance();
    bool match(char expected);

    void skipWhitespace();
    Token makeToken(TokenType type) const;
    Token errorToken(TokenType type, const std::string& message);
    void error(Token& token, const std::string& message);

    std::string fileName_;
    std::string source_;
    DiagnosticList& diagnostics_;

    std::size_t pos_ = 0;  // the next character to read
    int line_ = 1;
    int column_ = 1;

    // Where the current token starts.
    std::size_t tokenStart_ = 0;
    SourceLocation tokenLoc_;
};
