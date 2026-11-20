// Unit tests for the highlighter and the two output writers.
//
// Usage: highlighter_tests <tests folder>   (the folder with valid/ and invalid/)

#include <cstddef>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ansi_writer.hpp"
#include "diagnostics.hpp"
#include "highlighter.hpp"
#include "html_writer.hpp"
#include "lexer.hpp"
#include "parser.hpp"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        std::cout << "FAILED: " << what << '\n';
        failures++;
    }
}

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// Everything the writers need for one source text.
struct Highlighted {
    std::vector<Token> tokens;
    std::vector<Category> categories;
};

Highlighted highlight(const std::string& source) {
    DiagnosticList diagnostics;
    Lexer lexer("test.bminor", source, diagnostics);
    Highlighted result;
    result.tokens = lexer.tokenize();
    Parser parser(result.tokens, diagnostics);
    std::unique_ptr<Program> program = parser.parseProgram();
    result.categories = classifyTokens(result.tokens, *program, diagnostics);
    return result;
}

// The category of the n-th token (counting from 0) whose text is `lexeme`.
Category categoryOf(const Highlighted& h, const std::string& lexeme, int n = 0) {
    for (std::size_t i = 0; i < h.tokens.size(); i++) {
        if (h.tokens[i].lexeme == lexeme && n-- == 0) {
            return h.categories[i];
        }
    }
    return Category::Plain;
}

// The ANSI output with every escape sequence \e[...m removed.
std::string withoutAnsiCodes(const std::string& text) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            while (i < text.size() && text[i] != 'm') {
                i++;
            }
        } else {
            result += text[i];
        }
    }
    return result;
}

// The text inside <pre> of an HTML page, with the tags removed and the
// escaped characters turned back.
std::string preText(const std::string& page) {
    const std::size_t start = page.find("<pre>\n") + 6;
    const std::size_t end = page.rfind("</pre>");
    std::string result;
    bool inTag = false;
    for (std::size_t i = start; i < end; i++) {
        if (page[i] == '<') {
            inTag = true;
        } else if (page[i] == '>') {
            inTag = false;
        } else if (!inTag) {
            result += page[i];
        }
    }
    std::string unescaped;
    for (std::size_t i = 0; i < result.size(); i++) {
        if (result.compare(i, 4, "&lt;") == 0) {
            unescaped += '<';
            i += 3;
        } else if (result.compare(i, 4, "&gt;") == 0) {
            unescaped += '>';
            i += 3;
        } else if (result.compare(i, 5, "&amp;") == 0) {
            unescaped += '&';
            i += 4;
        } else {
            unescaped += result[i];
        }
    }
    return unescaped;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cout << "usage: highlighter_tests <tests folder>\n";
        return 1;
    }
    const std::string folder = argv[1];

    // A function name and a variable look the same as tokens; the tree tells
    // them apart (the examples of sub-phase 7 in the plan).
    Highlighted h = highlight("f: function void () = { x = f(x); }");
    check(categoryOf(h, "f", 0) == Category::Function, "declared function name");
    check(categoryOf(h, "f", 1) == Category::Function, "called function name");
    check(categoryOf(h, "x", 0) == Category::Variable, "assigned variable");
    check(categoryOf(h, "x", 1) == Category::Variable, "argument variable");

    h = highlight("square: function integer (x: integer) = { return x^2; }");
    check(categoryOf(h, "square") == Category::Function, "square is a function");
    check(categoryOf(h, "x") == Category::Variable, "the parameter x is a variable");
    check(categoryOf(h, "integer") == Category::TypeName, "integer is a type name");
    check(categoryOf(h, "function") == Category::Keyword, "function is a keyword (Table 1)");
    check(categoryOf(h, "return") == Category::Keyword, "return is a keyword");
    check(categoryOf(h, "^") == Category::Operator, "^ is an operator");
    check(categoryOf(h, "2") == Category::Number, "2 is a number");

    h = highlight("b: boolean = true; s: string = \"hi\"; c: char = 'c'; // note");
    check(categoryOf(h, "boolean") == Category::TypeName, "boolean is a type name");
    check(categoryOf(h, "true") == Category::Boolean, "true is a Boolean");
    check(categoryOf(h, "\"hi\"") == Category::Text, "a string is text");
    check(categoryOf(h, "'c'") == Category::Text, "a char is text");
    check(categoryOf(h, "// note") == Category::Comment, "a comment");
    check(categoryOf(h, ";") == Category::Plain, "punctuation has no colour");

    // Lexical and syntax errors are marked.
    h = highlight("x: integer = 5 6; y: integer = 1 @ 2; s: string = \"open");
    check(categoryOf(h, "6") == Category::Error, "the token of a syntax error");
    check(categoryOf(h, "@") == Category::Error, "an INVALID token");
    check(categoryOf(h, "\"open") == Category::Error, "an unterminated string");

    // For every test program: one category per token, and both writers keep
    // the source text exactly.
    for (const char* file :
         {"valid/factorial.bminor", "valid/all_tokens.bminor", "valid/slide_examples.bminor",
          "valid/precedence.bminor", "invalid/bad_char.bminor", "invalid/lexical_errors.bminor",
          "invalid/page13.bminor", "invalid/syntax_errors.bminor"}) {
        const std::string source = readFile(folder + "/" + file);
        check(!source.empty(), std::string(file) + ": cannot read");
        h = highlight(source);
        check(h.categories.size() == h.tokens.size(), std::string(file) + ": one category per token");

        std::ostringstream ansi;
        writeAnsi(source, h.tokens, h.categories, ansi);
        check(withoutAnsiCodes(ansi.str()) == source,
              std::string(file) + ": ANSI output without its codes is the source");

        std::ostringstream html;
        writeHtml(source, h.tokens, h.categories, file, html);
        check(preText(html.str()) == source,
              std::string(file) + ": the text of the HTML page is the source");
        check(html.str().find("<script") == std::string::npos, std::string(file) + ": no script");
    }

    if (failures == 0) {
        std::cout << "all highlighter tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
