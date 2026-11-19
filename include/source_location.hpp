#pragma once

#include <string>

// A position in a source file. Lines and columns start at 1.
struct SourceLocation {
    std::string file;
    int line = 1;
    int column = 1;
};
