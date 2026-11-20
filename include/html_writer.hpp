#pragma once

#include <ostream>
#include <string>
#include <vector>

#include "highlighter.hpp"
#include "token.hpp"

// Writes the source as a standalone HTML page: an embedded style sheet and
// one <pre> block in which every token is a <span> whose class names its
// category, such as <span class="kw">. The page needs no JavaScript and no
// other file.
void writeHtml(const std::string& source, const std::vector<Token>& tokens,
               const std::vector<Category>& categories, const std::string& title,
               std::ostream& out);
