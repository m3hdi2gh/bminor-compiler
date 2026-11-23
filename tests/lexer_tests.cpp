// Unit tests for the lexer. Every failed check prints one line, and the
// program exits with 1 if any check failed.

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "diagnostics.hpp"
#include "lexer.hpp"
#include "token.hpp"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        std::cout << "FAILED: " << what << '\n';
        failures++;
    }
}

std::vector<Token> lex(const std::string& source) {
    DiagnosticList diagnostics;
    Lexer lexer("test.bminor", source, diagnostics);
    return lexer.tokenize();
}

// The tokens of a source text in the --tokens form, without locations.
std::string tokensOf(const std::string& source) {
    std::string text;
    for (const Token& token : lex(source)) {
        if (!text.empty()) {
            text += ' ';
        }
        text += tokenToString(token);
    }
    return text;
}

void checkTokens(const std::string& source, const std::string& expected) {
    const std::string actual = tokensOf(source);
    check(actual == expected,
          "tokens of " + source + "\n  expected: " + expected + "\n  actual:   " + actual);
}

// The line and column of a byte offset, counted again from the start of the
// source by the rules of docs/lexical-spec.md, section 2.
SourceLocation locationOf(const std::string& source, std::size_t offset) {
    SourceLocation loc;
    for (std::size_t i = 0; i < offset; i++) {
        const unsigned char c = source[i];
        if (c == '\n') {
            loc.line++;
            loc.column = 1;
        } else if ((c & 0xC0) != 0x80) {  // not a UTF-8 continuation byte
            loc.column++;
        }
    }
    return loc;
}

// Checks what must hold for any input, valid or not:
// - EOF is the last token, and only the last one;
// - only whitespace lies between two tokens;
// - the lexemes and the whitespace between them give back the source exactly;
// - every token has the line and column of its first character.
// It stops at the first problem, so that a bad input prints one line.
void checkProperties(const std::string& source, const std::string& name) {
    const std::vector<Token> tokens = lex(source);
    std::string rebuilt;
    std::size_t pos = 0;
    for (std::size_t i = 0; i < tokens.size(); i++) {
        const Token& token = tokens[i];
        const std::string where = name + ", token " + std::to_string(i) + ": ";
        const bool last = i + 1 == tokens.size();
        if ((token.type == TokenType::EndOfFile) != last) {
            check(false, where + "EOF must be the last token");
            return;
        }
        if (token.offset < pos || token.offset + token.lexeme.size() > source.size()) {
            check(false, where + "offset out of order");
            return;
        }
        const std::string gap = source.substr(pos, token.offset - pos);
        if (gap.find_first_not_of(" \t\r\n") != std::string::npos) {
            check(false, where + "text between tokens is not whitespace");
            return;
        }
        if (source.compare(token.offset, token.lexeme.size(), token.lexeme) != 0) {
            check(false, where + "lexeme differs from the source");
            return;
        }
        const SourceLocation loc = locationOf(source, token.offset);
        if (token.loc.line != loc.line || token.loc.column != loc.column) {
            check(false, where + "wrong line or column");
            return;
        }
        rebuilt += gap + token.lexeme;
        pos = token.offset + token.lexeme.size();
    }
    check(rebuilt == source, name + ": lexemes and whitespace do not rebuild the source");
}

// Random text made mostly of characters that mean something to the lexer,
// with random bytes and Persian letters mixed in.
std::string randomSource(std::mt19937& generator, std::size_t length) {
    const std::string pieces = "abz_09 \t\r\n\"'\\/*+-<>=!&|%^(){}[],;:@#";
    std::uniform_int_distribution<std::size_t> pickPiece(0, pieces.size() - 1);
    std::uniform_int_distribution<int> pickKind(0, 9);
    std::uniform_int_distribution<int> pickByte(0, 255);
    std::string text;
    while (text.size() < length) {
        const int kind = pickKind(generator);
        if (kind == 0) {
            text += static_cast<char>(pickByte(generator));
        } else if (kind == 1) {
            text += "\xD8\xA8";  // the Persian letter beh in UTF-8
        } else {
            text += pieces[pickPiece(generator)];
        }
    }
    return text;
}

}  // namespace

int main() {
    // The examples of docs/lexical-spec.md, section 4.3.
    checkTokens("a<=b", "IDENT(a) OP(<=) IDENT(b) EOF");
    checkTokens("x==y", "IDENT(x) OP(==) IDENT(y) EOF");
    checkTokens("x&&y", "IDENT(x) OP(&&) IDENT(y) EOF");
    checkTokens("x=-1", "IDENT(x) ASSIGN OP(-) INT(1) EOF");
    checkTokens("i+++j", "IDENT(i) OP(++) OP(+) IDENT(j) EOF");
    checkTokens("x-1", "IDENT(x) OP(-) INT(1) EOF");
    checkTokens("return", "KW(return) EOF");
    checkTokens("returnx", "IDENT(returnx) EOF");
    checkTokens("Return", "IDENT(Return) EOF");
    checkTokens("true", "BOOL(true) EOF");
    checkTokens("123abc", "INT(123) IDENT(abc) EOF");
    checkTokens("a//b", "IDENT(a) COMMENT(//b) EOF");
    checkTokens("\"a // b\"", "STRING(\"a // b\") EOF");
    checkTokens("'\\''", "CHAR('\\'') EOF");
    checkTokens("/* a /* b */ c */", "COMMENT(/* a /* b */) IDENT(c) OP(*) OP(/) EOF");
    checkTokens("a & b", "IDENT(a) INVALID('&') IDENT(b) EOF");

    // Every two-character operator is one token.
    checkTokens("<= >= == != && || ++ --",
                "OP(<=) OP(>=) OP(==) OP(!=) OP(&&) OP(||) OP(++) OP(--) EOF");

    // An empty file, and a file with only a comment.
    checkTokens("", "EOF");
    checkTokens("// only a comment\n", "COMMENT(// only a comment) EOF");

    // Values of literals.
    std::vector<Token> tokens = lex("007 9223372036854775807");
    check(tokens[0].intValue == 7, "value of 007");
    check(tokens[1].intValue == std::numeric_limits<std::int64_t>::max(), "largest integer");

    tokens = lex("'a' '\\n' '\\0' '\\t' '\\''");
    check(tokens[0].charValue == 'a', "value of 'a'");
    check(tokens[1].charValue == '\n', "value of '\\n'");
    check(tokens[2].charValue == '\0', "value of '\\0'");
    check(tokens[3].charValue == 't', "value of '\\t' is the letter t");
    check(tokens[4].charValue == '\'', "value of '\\''");

    tokens = lex("\"say \\\"hi\\\"\\n\\0\"");
    check(tokens[0].stringValue == std::string("say \"hi\"\n") + '\0', "string value with escapes");

    // The limit of 256 counts characters, not bytes: a Persian letter takes
    // two bytes in UTF-8 and is still one character.
    const std::string persianLetter = "\xD8\xB3";
    for (const std::string& one : {std::string("a"), persianLetter}) {
        std::string text;
        for (int i = 0; i < 256; i++) {
            text += one;
        }
        check(!lex('"' + text + '"')[0].malformed, "string of 256 characters");
        check(lex('"' + text + one + '"')[0].malformed, "string of 257 characters");
    }
    check(!lex(std::string(256, 'a'))[0].malformed, "identifier of 256 characters");
    check(lex(std::string(257, 'a'))[0].malformed, "identifier of 257 characters");

    // A broken token keeps its category and is marked as malformed.
    tokens = lex("\"open\n'' @");
    check(tokens[0].type == TokenType::String && tokens[0].malformed, "unterminated string");
    check(tokens[1].type == TokenType::Char && tokens[1].malformed, "empty character literal");
    check(tokens[2].type == TokenType::Invalid && tokens[2].malformed, "unexpected character");

    // The properties above, on a few hand-written inputs and many random ones.
    const std::vector<std::string> samples = {
        "",
        "x: integer = 5@;\ny: integer = 10;\n",
        "s: string = \"open\n'' 'ab' 'x;\r\n\"a\\\n/* open",
        "/* \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 */ x = \xD8\xA8;\r\n",
    };
    for (std::size_t i = 0; i < samples.size(); i++) {
        checkProperties(samples[i], "sample " + std::to_string(i));
    }
    std::mt19937 generator(2026);  // a fixed seed, so that every run tests the same inputs
    for (int i = 0; i < 2000; i++) {
        checkProperties(randomSource(generator, i % 300), "random input " + std::to_string(i));
    }

    if (failures == 0) {
        std::cout << "all lexer tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
