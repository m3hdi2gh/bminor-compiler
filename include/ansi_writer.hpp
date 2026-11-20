#pragma once

#include <ostream>
#include <string>
#include <vector>

#include "highlighter.hpp"
#include "token.hpp"

// Writes the source with ANSI colour codes, for a terminal. Every token is
// wrapped in the code of its category and the reset code \e[0m, and the text
// between tokens (whitespace) is copied unchanged, so removing the escape
// codes gives back the source byte for byte.
void writeAnsi(const std::string& source, const std::vector<Token>& tokens,
               const std::vector<Category>& categories, std::ostream& out);
