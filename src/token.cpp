#include "token.hpp"

namespace {

// Line breaks inside a block comment are shown as \n, so that every token
// stays on one line of the --tokens output.
std::string oneLine(const std::string& text) {
    std::string result;
    for (char c : text) {
        if (c == '\n') {
            result += "\\n";
        } else if (c == '\r') {
            result += "\\r";
        } else {
            result += c;
        }
    }
    return result;
}

}  // namespace

const char* tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::Keyword: return "KW";
        case TokenType::Identifier: return "IDENT";
        case TokenType::Integer: return "INT";
        case TokenType::Boolean: return "BOOL";
        case TokenType::Char: return "CHAR";
        case TokenType::String: return "STRING";
        case TokenType::Operator: return "OP";
        case TokenType::Assign: return "ASSIGN";
        case TokenType::LParen: return "LPAREN";
        case TokenType::RParen: return "RPAREN";
        case TokenType::LBrace: return "LBRACE";
        case TokenType::RBrace: return "RBRACE";
        case TokenType::LBracket: return "LBRACKET";
        case TokenType::RBracket: return "RBRACKET";
        case TokenType::Comma: return "COMMA";
        case TokenType::Semicolon: return "SEMI";
        case TokenType::Colon: return "COLON";
        case TokenType::Comment: return "COMMENT";
        case TokenType::Invalid: return "INVALID";
        case TokenType::EndOfFile: return "EOF";
    }
    return "?";
}

std::string tokenToString(const Token& token) {
    const std::string name = tokenTypeName(token.type);
    switch (token.type) {
        case TokenType::Keyword:
        case TokenType::Identifier:
        case TokenType::Integer:
        case TokenType::Boolean:
        case TokenType::Char:
        case TokenType::String:
        case TokenType::Operator:
        case TokenType::Comment:
            return name + "(" + oneLine(token.lexeme) + ")";
        case TokenType::Invalid:
            return name + "(" + describeCharacter(token.lexeme) + ")";
        default:
            return name;
    }
}

std::string describeCharacter(const std::string& bytes) {
    if (bytes.size() == 1 && bytes[0] >= ' ' && bytes[0] <= '~') {
        return "'" + bytes + "'";
    }
    const char* hexDigits = "0123456789ABCDEF";
    std::string result;
    for (unsigned char byte : bytes) {
        if (!result.empty()) {
            result += ' ';
        }
        result += "0x";
        result += hexDigits[byte / 16];
        result += hexDigits[byte % 16];
    }
    return result;
}
