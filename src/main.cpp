// bminor - front end for the B-Minor language.
//
// This file only handles the command line: it decides which stage to run
// and on which file. The stages themselves live in their own modules.

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ansi_writer.hpp"
#include "ast_printer.hpp"
#include "diagnostics.hpp"
#include "highlighter.hpp"
#include "html_writer.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "token.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX  // keeps windows.h from defining min and max as macros
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

namespace {

enum class Mode {
    None,
    Tokens,         // print the token stream
    Ast,            // print the abstract syntax tree
    HighlightAnsi,  // coloured source for the terminal
    HighlightHtml   // coloured source as a standalone HTML file
};

struct Options {
    Mode mode = Mode::None;
    std::string inputPath;
    std::string outputPath;  // only used with --highlight
};

void printUsage(std::ostream& out) {
    out << "Usage: bminor <mode> <file> [-o <output>]\n"
        << "\n"
        << "Modes:\n"
        << "  --tokens           print the token stream of <file>\n"
        << "  --ast              print the abstract syntax tree of <file>\n"
        << "  --highlight=ansi   print <file> with ANSI colours\n"
        << "  --highlight=html   write <file> as highlighted HTML\n"
        << "\n"
        << "Options:\n"
        << "  -o <output>        write the highlighted output to a file\n"
        << "  --help             show this message\n";
}

// Fills `options` from argv. Returns false and prints a message
// when the arguments do not make sense.
bool parseArguments(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--tokens") {
            options.mode = Mode::Tokens;
        } else if (arg == "--ast") {
            options.mode = Mode::Ast;
        } else if (arg == "--highlight=ansi") {
            options.mode = Mode::HighlightAnsi;
        } else if (arg == "--highlight=html") {
            options.mode = Mode::HighlightHtml;
        } else if (arg == "-o") {
            if (i + 1 >= argc) {
                std::cerr << "bminor: -o needs a file name\n";
                return false;
            }
            options.outputPath = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "bminor: unknown option '" << arg << "'\n";
            return false;
        } else if (options.inputPath.empty()) {
            options.inputPath = arg;
        } else {
            std::cerr << "bminor: more than one input file given\n";
            return false;
        }
    }

    if (options.mode == Mode::None) {
        std::cerr << "bminor: no mode given\n";
        return false;
    }
    if (options.inputPath.empty()) {
        std::cerr << "bminor: no input file given\n";
        return false;
    }
    return true;
}

// Reads the whole file into `text`. Returns false if it cannot be opened.
bool readFile(const std::string& path, std::string& text) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    text = buffer.str();
    return true;
}

// One token per line, followed by its line and column: KW(return) 3:5
void printTokens(const std::vector<Token>& tokens, std::ostream& out) {
    for (const Token& token : tokens) {
        out << tokenToString(token) << ' ' << token.loc.line << ':' << token.loc.column << '\n';
    }
}

// The lexer and the parser report their errors separately, so the errors are
// sorted by their position in the file before printing.
void printDiagnostics(const DiagnosticList& diagnostics, std::ostream& out) {
    std::vector<Diagnostic> sorted = diagnostics.items();
    std::stable_sort(sorted.begin(), sorted.end(), [](const Diagnostic& a, const Diagnostic& b) {
        if (a.loc.line != b.loc.line) {
            return a.loc.line < b.loc.line;
        }
        return a.loc.column < b.loc.column;
    });
    for (const Diagnostic& diagnostic : sorted) {
        out << diagnostic.toString() << '\n';
    }
}

// Windows consoles show ANSI colours only after this mode is switched on.
// Other systems, and Windows when the output is not a console, need nothing.
void enableAnsiColours() {
#ifdef _WIN32
    const HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(console, &mode)) {
        SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

// The highlighted output copies the line breaks of the source. On Windows,
// standard output is in text mode, which writes every line feed as CR LF, so
// a file with Windows line endings would come out with CR CR LF. Binary mode
// writes the bytes as they are. Other systems have no text mode.
bool keepLineEndingsOnStdout() {
#ifdef _WIN32
    return _setmode(_fileno(stdout), _O_BINARY) != -1;
#else
    return true;
#endif
}

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--help") {
            printUsage(std::cout);
            return 0;
        }
    }

    Options options;
    if (!parseArguments(argc, argv, options)) {
        printUsage(std::cerr);
        return 1;
    }

    std::string source;
    if (!readFile(options.inputPath, source)) {
        std::cerr << "bminor: cannot open '" << options.inputPath << "'\n";
        return 1;
    }

    DiagnosticList diagnostics;
    Lexer lexer(options.inputPath, source, diagnostics);
    const std::vector<Token> tokens = lexer.tokenize();

    if (options.mode == Mode::Tokens) {
        printTokens(tokens, std::cout);
    } else if (options.mode == Mode::Ast) {
        Parser parser(tokens, diagnostics);
        const std::unique_ptr<Program> program = parser.parseProgram();
        AstPrinter printer(std::cout);
        printer.print(*program);
    } else {
        // --highlight=ansi and --highlight=html. The tree decides the colour
        // of each name, so the program is parsed first; the colours are given
        // even if it has errors.
        Parser parser(tokens, diagnostics);
        const std::unique_ptr<Program> program = parser.parseProgram();
        const std::vector<Category> categories = classifyTokens(tokens, *program, diagnostics);

        // The result goes to the -o file if there is one, else to the screen.
        std::ostream* out = &std::cout;
        std::ofstream file;
        if (!options.outputPath.empty()) {
            file.open(options.outputPath, std::ios::binary);
            if (!file) {
                std::cerr << "bminor: cannot write '" << options.outputPath << "'\n";
                return 1;
            }
            out = &file;
        }

        if (out == &std::cout) {
            if (!keepLineEndingsOnStdout()) {
                std::cerr << "bminor: cannot set stdout to binary mode\n";
                return 1;
            }
            if (options.mode == Mode::HighlightAnsi) {
                enableAnsiColours();
            }
        }

        if (options.mode == Mode::HighlightAnsi) {
            writeAnsi(source, tokens, categories, *out);
        } else {
            writeHtml(source, tokens, categories, options.inputPath, *out);
        }
    }

    printDiagnostics(diagnostics, std::cerr);
    return diagnostics.hasErrors() ? 1 : 0;
}
