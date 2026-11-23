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

bool isLineBreak(char c) { return c == '\n' || c == '\r'; }

// In UTF-8, a character outside ASCII is one lead byte (11xxxxxx) followed
// by one to three continuation bytes (10xxxxxx).
bool isLeadByte(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0xC0; }

bool isContinuationByte(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

// The number of characters in `text`, counted like columns: a continuation
// byte belongs to the character before it.
std::size_t characterCount(const std::string& text) {
    std::size_t count = 0;
    for (const char c : text) {
        if (!isContinuationByte(c)) {
            count++;
        }
    }
    return count;
}

// The character that an escape stands for: \n is a line feed, \0 is the
// null character, and a backslash before any other character gives that
// character itself, so \t is just the letter t.
char escapeValue(char c) {
    if (c == 'n') {
        return '\n';
    }
    if (c == '0') {
        return '\0';
    }
    return c;
}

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
        case '"':
            return scanString();
        case '\'':
            return scanChar();
        case '/':
            if (match('/')) {
                return scanLineComment();
            }
            if (match('*')) {
                return scanBlockComment();
            }
            return makeToken(TokenType::Operator);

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

// String state. The opening quote is already read. A string ends at the
// closing quote and cannot contain a line break: if the line or the file
// ends first, the string is unterminated and the token stops before the
// line break.
Token Lexer::scanString() {
    std::string value;
    while (!atEnd() && !isLineBreak(peek())) {
        char c = advance();
        if (c == '"') {
            Token token = makeToken(TokenType::String);
            token.stringValue = value;
            if (characterCount(value) > kMaxLength) {
                error(token, "string literal longer than 256 characters");
            }
            return token;
        }
        if (c == '\\') {
            if (atEnd() || isLineBreak(peek())) {
                break;
            }
            c = escapeValue(advance());
        }
        value += c;
    }
    Token token = errorToken(TokenType::String, "unterminated string literal");
    token.stringValue = value;
    return token;
}

// Character state. The opening quote is already read. A character literal
// holds one character or one escape, followed by the closing quote.
Token Lexer::scanChar() {
    if (match('\'')) {
        return errorToken(TokenType::Char, "empty character literal");
    }
    if (atEnd() || isLineBreak(peek())) {
        return errorToken(TokenType::Char, "missing closing quote in character literal");
    }

    char value = advance();
    if (value == '\\') {
        if (atEnd() || isLineBreak(peek())) {
            return errorToken(TokenType::Char, "missing closing quote in character literal");
        }
        value = escapeValue(advance());
    }
    if (match('\'')) {
        Token token = makeToken(TokenType::Char);
        token.charValue = value;
        return token;
    }

    // No closing quote right after the character. If another quote comes
    // later on this line, the literal runs up to it and has too many
    // characters; otherwise the literal ends here without its quote.
    const std::size_t quote = findClosingQuote();
    if (quote == std::string::npos) {
        return errorToken(TokenType::Char, "missing closing quote in character literal");
    }
    while (pos_ <= quote) {
        advance();
    }
    return errorToken(TokenType::Char,
                      "character literal must contain one ASCII character or one escape");
}

// The position of the next ' on the current line, or npos if there is none.
// A quote after a backslash is escaped and does not count.
std::size_t Lexer::findClosingQuote() const {
    std::size_t i = pos_;
    while (i < source_.size() && !isLineBreak(source_[i])) {
        if (source_[i] == '\'') {
            return i;
        }
        if (source_[i] == '\\' && i + 1 < source_.size() && !isLineBreak(source_[i + 1])) {
            i += 2;  // skip the escaped character
        } else {
            i += 1;
        }
    }
    return std::string::npos;
}

// Line comment: from // to the end of the line. The line break is not part
// of the comment.
Token Lexer::scanLineComment() {
    while (!atEnd() && !isLineBreak(peek())) {
        advance();
    }
    return makeToken(TokenType::Comment);
}

// Block comment: from /* to the first */, so comments do not nest. If the
// file ends first, the comment runs to the end of the file.
Token Lexer::scanBlockComment() {
    while (!atEnd()) {
        if (advance() == '*' && match('/')) {
            return makeToken(TokenType::Comment);
        }
    }
    return errorToken(TokenType::Comment, "unterminated block comment");
}

// A character that cannot start any token. If it is the first byte of a
// UTF-8 character, the rest of that character is read too, so that it gives
// one token and one error.
Token Lexer::scanInvalid() {
    if (isLeadByte(source_[tokenStart_])) {
        while (isContinuationByte(peek()) && pos_ - tokenStart_ < 4) {
            advance();
        }
    }
    Token token = makeToken(TokenType::Invalid);
    error(token, "unexpected character " + describeCharacter(token.lexeme));
    return token;
}

bool Lexer::atEnd() const { return pos_ >= source_.size(); }

char Lexer::peek() const { return atEnd() ? '\0' : source_[pos_]; }

// Reads one character and keeps the line and column up to date. A new line
// starts after LF, so both LF and CR LF line endings work. The continuation
// bytes of a UTF-8 character do not move the column, so a character such as
// a Persian letter counts as one column.
char Lexer::advance() {
    if (atEnd()) {
        return '\0';
    }
    const char c = source_[pos_++];
    if (c == '\n') {
        line_++;
        column_ = 1;
    } else if (!isContinuationByte(c)) {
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

// Like makeToken(), for a token that has a lexical error.
Token Lexer::errorToken(TokenType type, const std::string& message) {
    Token token = makeToken(type);
    error(token, message);
    return token;
}

// Reports an error at the start of the token and marks the token.
void Lexer::error(Token& token, const std::string& message) {
    token.malformed = true;
    diagnostics_.error(token.loc, message);
}
