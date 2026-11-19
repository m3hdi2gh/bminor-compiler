#include "lexer.hpp"

#include <cstdint>
#include <limits>
#include <unordered_set>
#include <utility>

namespace {

// The reserved words of B-Minor except true and false, which are Boolean
// literals (docs/lexical-spec.md, section 3.3).
const std::unordered_set<std::string> kKeywords = {
    "array",   "boolean", "char",   "else",   "for",  "function", "if",
    "integer", "print",   "return", "string", "void", "while",
};

// The longest identifier or string literal allowed.
const std::size_t kMaxLength = 256;

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

}  // namespace

Lexer::Lexer(std::string fileName, std::string source, DiagnosticList& diagnostics)
    : fileName_(std::move(fileName)), source_(std::move(source)), diagnostics_(diagnostics) {}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    do {
        tokens.push_back(scanToken());
    } while (tokens.back().type != TokenType::EndOfFile);
    return tokens;
}

// The start state of the DFA: skip whitespace, remember where the token
// starts and choose the next state from its first character.
Token Lexer::scanToken() {
    skipWhitespace();
    tokenStart_ = pos_;
    tokenLoc_ = {fileName_, line_, column_};
    if (atEnd()) {
        return makeToken(TokenType::EndOfFile);
    }

    const char c = advance();
    if (isLetter(c)) {
        return scanWord();
    }
    if (isDigit(c)) {
        return scanNumber();
    }

    switch (c) {
        // Longest match: when the next character completes a two-character
        // operator, it becomes part of the token.
        case '+':
        case '-':
            match(c);  // ++ or --
            return makeToken(TokenType::Operator);
        case '<':
        case '>':
        case '!':
            match('=');  // <= >= !=
            return makeToken(TokenType::Operator);
        case '=':
            if (match('=')) {
                return makeToken(TokenType::Operator);  // ==
            }
            return makeToken(TokenType::Assign);
        case '&':
        case '|': {
            if (match(c)) {
                return makeToken(TokenType::Operator);  // && or ||
            }
            // A single & or | is not a B-Minor operator.
            Token token = makeToken(TokenType::Invalid);
            const std::string doubled(2, c);
            error(token,
                  "unexpected character '" + token.lexeme + "' (did you mean '" + doubled + "'?)");
            return token;
        }
        case '*':
        case '/':
        case '%':
        case '^':
            return makeToken(TokenType::Operator);

        case '(': return makeToken(TokenType::LParen);
        case ')': return makeToken(TokenType::RParen);
        case '{': return makeToken(TokenType::LBrace);
        case '}': return makeToken(TokenType::RBrace);
        case '[': return makeToken(TokenType::LBracket);
        case ']': return makeToken(TokenType::RBracket);
        case ',': return makeToken(TokenType::Comma);
        case ';': return makeToken(TokenType::Semicolon);
        case ':': return makeToken(TokenType::Colon);

        default:
            return scanInvalid();
    }
}

// Word state. The whole word is read with the identifier pattern and then
// looked up among the reserved words. This gives keywords priority over
// identifiers without making the match shorter: "returnx" is one identifier.
Token Lexer::scanWord() {
    while (isLetter(peek()) || isDigit(peek())) {
        advance();
    }
    Token token = makeToken(TokenType::Identifier);
    if (kKeywords.count(token.lexeme) > 0) {
        token.type = TokenType::Keyword;
    } else if (token.lexeme == "true" || token.lexeme == "false") {
        token.type = TokenType::Boolean;
    } else if (token.lexeme.size() > kMaxLength) {
        error(token, "identifier longer than 256 characters");
    }
    return token;
}

// Number state: decimal digits. The sign is never part of the literal, so
// the value must fit in 0 .. 2^63 - 1.
Token Lexer::scanNumber() {
    while (isDigit(peek())) {
        advance();
    }
    Token token = makeToken(TokenType::Integer);

    const std::int64_t max = std::numeric_limits<std::int64_t>::max();
    std::int64_t value = 0;
    for (char c : token.lexeme) {
        const int digit = c - '0';
        if (value > (max - digit) / 10) {  // value * 10 + digit would not fit
            error(token, "integer literal out of range (maximum is 9223372036854775807)");
            return token;
        }
        value = value * 10 + digit;
    }
    token.intValue = value;
    return token;
}

// A character that cannot start any token.
Token Lexer::scanInvalid() {
    Token token = makeToken(TokenType::Invalid);
    error(token, "unexpected character " + describeCharacter(token.lexeme));
    return token;
}

bool Lexer::atEnd() const { return pos_ >= source_.size(); }

char Lexer::peek() const { return atEnd() ? '\0' : source_[pos_]; }

// Reads one character and keeps the line and column up to date. A new line
// starts after LF, so both LF and CR LF line endings work.
char Lexer::advance() {
    if (atEnd()) {
        return '\0';
    }
    const char c = source_[pos_++];
    if (c == '\n') {
        line_++;
        column_ = 1;
    } else {
        column_++;
    }
    return c;
}

// Reads the next character only if it is the expected one.
bool Lexer::match(char expected) {
    if (atEnd() || source_[pos_] != expected) {
        return false;
    }
    advance();
    return true;
}

void Lexer::skipWhitespace() {
    while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') {
        advance();
    }
}

// A token of the given type, made of the text read since the token started.
Token Lexer::makeToken(TokenType type) const {
    Token token;
    token.type = type;
    token.lexeme = source_.substr(tokenStart_, pos_ - tokenStart_);
    token.loc = tokenLoc_;
    token.offset = tokenStart_;
    return token;
}

// Reports an error at the start of the token and marks the token.
void Lexer::error(Token& token, const std::string& message) {
    token.malformed = true;
    diagnostics_.error(token.loc, message);
}
