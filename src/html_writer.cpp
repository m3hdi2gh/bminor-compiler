#include "html_writer.hpp"

#include <cstddef>

namespace {

// The CSS class of each category. Plain text gets no <span>.
const char* cssClass(Category category) {
    switch (category) {
        case Category::Keyword: return "kw";
        case Category::TypeName: return "type";
        case Category::Variable: return "var";
        case Category::Function: return "fn";
        case Category::Number: return "num";
        case Category::Text: return "lit";
        case Category::Boolean: return "bool";
        case Category::Operator: return "op";
        case Category::Comment: return "com";
        case Category::Error: return "err";
        case Category::Plain: return nullptr;
    }
    return nullptr;
}

// The colours of Table 1 (page 14 of the project statement), on a dark
// background like a terminal's.
const char* const kStyle =
    "body { background: #1e1e1e; color: #d4d4d4; margin: 2em; }\n"
    "pre { font-family: Consolas, 'Courier New', monospace; font-size: 15px;\n"
    "      line-height: 1.5; }\n"
    ".kw { color: #569cd6; font-weight: bold; }\n"
    ".type { color: #4ec9b0; }\n"
    ".var { color: #d4d4d4; }\n"
    ".fn { color: #dcdcaa; }\n"
    ".num, .bool { color: #ff9e3b; }\n"
    ".lit { color: #98c379; }\n"
    ".op { color: #c8c8c8; }\n"
    ".com { color: #7f7f7f; font-style: italic; }\n"
    ".err { text-decoration: underline wavy red; }\n";

// Writes text with the characters that have a meaning in HTML escaped.
void writeEscaped(const std::string& text, std::ostream& out) {
    for (char c : text) {
        switch (c) {
            case '&': out << "&amp;"; break;
            case '<': out << "&lt;"; break;
            case '>': out << "&gt;"; break;
            default: out << c;
        }
    }
}

}  // namespace

void writeHtml(const std::string& source, const std::vector<Token>& tokens,
               const std::vector<Category>& categories, const std::string& title,
               std::ostream& out) {
    out << "<!DOCTYPE html>\n"
        << "<html>\n"
        << "<head>\n"
        << "<meta charset=\"utf-8\">\n"
        << "<title>";
    writeEscaped(title, out);
    out << "</title>\n"
        << "<style>\n"
        << kStyle << "</style>\n"
        << "</head>\n"
        << "<body>\n"
        // Browsers ignore a line break right after <pre>. Writing one here
        // keeps a line break at the start of the source from being lost.
        << "<pre>\n";

    std::size_t pos = 0;  // everything before pos has been written
    for (std::size_t i = 0; i < tokens.size(); i++) {
        const Token& token = tokens[i];
        writeEscaped(source.substr(pos, token.offset - pos), out);  // the whitespace before it
        const char* cls = cssClass(categories[i]);
        if (cls != nullptr && !token.lexeme.empty()) {
            out << "<span class=\"" << cls << "\">";
            writeEscaped(token.lexeme, out);
            out << "</span>";
        } else {
            writeEscaped(token.lexeme, out);
        }
        pos = token.offset + token.lexeme.size();
    }
    writeEscaped(source.substr(pos), out);

    out << "</pre>\n"
        << "</body>\n"
        << "</html>\n";
}
