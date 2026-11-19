#pragma once

#include <string>
#include <vector>

#include "source_location.hpp"

// One error in the source, with the place where it starts.
struct Diagnostic {
    SourceLocation loc;
    std::string message;

    // The printed form: "file:line:column: error: message".
    std::string toString() const;
};

// Collects the errors of every stage. A stage that finds an error adds it
// here and keeps going; main.cpp prints the list at the end.
class DiagnosticList {
public:
    void error(const SourceLocation& loc, const std::string& message);

    bool hasErrors() const { return !items_.empty(); }
    const std::vector<Diagnostic>& items() const { return items_; }

private:
    std::vector<Diagnostic> items_;
};
