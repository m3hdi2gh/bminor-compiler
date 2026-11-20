#include "ansi_writer.hpp"

#include <cstddef>

namespace {

// The ANSI codes for the colours of Table 1 (page 14 of the project
// statement). Plain text gets no code.
const char* ansiCode(Category category) {
    switch (category) {
        case Category::Keyword: return "34;1";      // bold blue
        case Category::TypeName: return "36";       // cyan
        case Category::Variable: return "39";       // the default colour
        case Category::Function: return "33";       // yellow
        case Category::Number: return "38;5;208";   // orange
        case Category::Text: return "32";           // green
        case Category::Boolean: return "38;5;208";  // orange
        case Category::Operator: return "37";       // light grey
        case Category::Comment: return "90;3";      // dark grey, italic
        case Category::Error: return "31;4";        // red, underlined
        case Category::Plain: return nullptr;
    }
    return nullptr;
}

}  // namespace

void writeAnsi(const std::string& source, const std::vector<Token>& tokens,
               const std::vector<Category>& categories, std::ostream& out) {
    std::size_t pos = 0;  // everything before pos has been written
    for (std::size_t i = 0; i < tokens.size(); i++) {
        const Token& token = tokens[i];
        out << source.substr(pos, token.offset - pos);  // the whitespace before the token
        const char* code = ansiCode(categories[i]);
        if (code != nullptr && !token.lexeme.empty()) {
            out << "\x1b[" << code << 'm' << token.lexeme << "\x1b[0m";
        } else {
            out << token.lexeme;
        }
        pos = token.offset + token.lexeme.size();
    }
    out << source.substr(pos);
}
