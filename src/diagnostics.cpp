#include "diagnostics.hpp"

std::string Diagnostic::toString() const {
    return loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) +
           ": error: " + message;
}

void DiagnosticList::error(const SourceLocation& loc, const std::string& message) {
    items_.push_back({loc, message});
}
