// Unit tests for the parser. For valid input it must build the tree without
// errors. For broken input it must not crash or stop, must report each error
// once, and must never leave a required part of a node empty.
//
// Usage: parser_tests <tests folder>   (the folder with valid/ and invalid/)

#include <cstddef>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "ast.hpp"
#include "ast_printer.hpp"
#include "diagnostics.hpp"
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

std::unique_ptr<Program> parse(const std::string& source, DiagnosticList& diagnostics) {
    Lexer lexer("test.bminor", source, diagnostics);
    const std::vector<Token> tokens = lexer.tokenize();
    Parser parser(tokens, diagnostics);
    return parser.parseProgram();
}

// Walks the whole tree and counts the required children that are null.
// Optional children, such as an else branch or a for clause, may be null.
class RequiredChildren : public Visitor {
public:
    int missing = 0;

    void visit(TypeNode& node) override {
        if (node.kind == TypeKind::Array) {
            need(node.elementType.get());
        } else {
            walk(node.elementType.get());
        }
        if (node.kind == TypeKind::Function) {
            need(node.returnType.get());
        } else {
            walk(node.returnType.get());
        }
        walk(node.size.get());
        needAll(node.params);
    }
    void visit(IntLiteral&) override {}
    void visit(BoolLiteral&) override {}
    void visit(CharLiteral&) override {}
    void visit(StringLiteral&) override {}
    void visit(Identifier&) override {}
    void visit(ErrorExpr&) override {}
    void visit(UnaryExpr& node) override { need(node.operand.get()); }
    void visit(PostfixExpr& node) override { need(node.operand.get()); }
    void visit(BinaryExpr& node) override {
        need(node.left.get());
        need(node.right.get());
    }
    void visit(AssignExpr& node) override {
        need(node.target.get());
        need(node.value.get());
    }
    void visit(CallExpr& node) override { needAll(node.args); }
    void visit(IndexExpr& node) override {
        need(node.array.get());
        need(node.index.get());
    }
    void visit(ArrayInit& node) override { needAll(node.elements); }
    void visit(BlockStmt& node) override { needAll(node.statements); }
    void visit(IfStmt& node) override {
        need(node.condition.get());
        need(node.thenBranch.get());
        walk(node.elseBranch.get());
    }
    void visit(ForStmt& node) override {
        walk(node.init.get());
        walk(node.condition.get());
        walk(node.step.get());
        need(node.body.get());
    }
    void visit(ReturnStmt& node) override { walk(node.value.get()); }
    void visit(PrintStmt& node) override { needAll(node.values); }
    void visit(ExprStmt& node) override { need(node.expr.get()); }
    void visit(DeclStmt& node) override { need(node.decl.get()); }
    void visit(VarDecl& node) override {
        need(node.typeNode.get());
        walk(node.init.get());
    }
    void visit(Param& node) override { need(node.typeNode.get()); }
    void visit(FuncDecl& node) override {
        need(node.typeNode.get());
        walk(node.body.get());
    }
    void visit(Program& node) override { needAll(node.declarations); }

private:
    void need(Node* node) {
        if (node == nullptr) {
            missing++;
        } else {
            node->accept(*this);
        }
    }
    void walk(Node* node) {
        if (node != nullptr) {
            node->accept(*this);
        }
    }
    template <typename T>
    void needAll(const std::vector<std::unique_ptr<T>>& nodes) {
        for (const auto& node : nodes) {
            need(node.get());
        }
    }
};

// Parses a source text and checks what must hold for any input: the tree has
// no missing required parts, and no error is reported twice.
// Returns the number of errors.
std::size_t checkAnyInput(const std::string& source, const std::string& name) {
    DiagnosticList diagnostics;
    std::unique_ptr<Program> program = parse(source, diagnostics);
    RequiredChildren required;
    program->accept(required);
    check(required.missing == 0, name + ": a required part of a node is null");

    std::set<std::tuple<int, int, std::string>> seen;
    for (const Diagnostic& d : diagnostics.items()) {
        const bool isNew = seen.insert({d.loc.line, d.loc.column, d.message}).second;
        check(isNew, name + ": reported twice: " + d.toString());
    }
    return diagnostics.items().size();
}

// Random text made mostly of B-Minor words and symbols.
std::string randomSource(std::mt19937& generator, std::size_t words) {
    const std::vector<std::string> pieces = {
        "if",  "else", "for", "while", "return", "print", "function", "integer", "array",
        "x",   "f",    "1",   "'a'",   "\"s\"",  "true",  "(",        ")",       "{",
        "}",   "[",    "]",   ";",     ":",      ",",     "=",        "+",       "-",
        "==",  "&&",   "!",   "++",    "^",      "@",     "\n",       "/*",      "*/"};
    std::uniform_int_distribution<std::size_t> pick(0, pieces.size() - 1);
    std::string text;
    for (std::size_t i = 0; i < words; i++) {
        text += pieces[pick(generator)] + " ";
    }
    return text;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cout << "usage: parser_tests <tests folder>\n";
        return 1;
    }
    const std::string folder = argv[1];

    // Valid programs: no errors. Every prefix of them, as if the file had
    // been cut off at that point, must not break the parser either.
    for (const char* file : {"valid/factorial.bminor", "valid/all_tokens.bminor",
                             "valid/slide_examples.bminor", "valid/precedence.bminor"}) {
        const std::string source = readFile(folder + "/" + file);
        check(!source.empty(), std::string(file) + ": cannot read");
        check(checkAnyInput(source, file) == 0, std::string(file) + ": has errors");
        for (std::size_t length = 0; length < source.size(); length++) {
            checkAnyInput(source.substr(0, length), std::string(file) + " cut at " +
                                                        std::to_string(length));
        }
    }

    // The example on page 13 of the project statement: two errors, and all
    // three declarations are still in the tree.
    {
        DiagnosticList diagnostics;
        const std::unique_ptr<Program> program =
            parse(readFile(folder + "/invalid/page13.bminor"), diagnostics);
        check(diagnostics.items().size() == 2, "page 13: two errors");
        check(program->declarations.size() == 3, "page 13: three declarations");
    }

    // A node starts at its first token. When that token is a parenthesis,
    // the node starts there, and the nodes inside keep their own positions.
    {
        DiagnosticList diagnostics;
        const std::unique_ptr<Program> program = parse(
            "x: integer = (1 + 2) * 3;\n"
            "f: function void () = { (a)[0]++; (a) = 1; }\n",
            diagnostics);
        std::ostringstream tree;
        AstPrinter printer(tree);
        printer.print(*program);
        for (const char* line : {
                 "init: BinaryExpr(op='*', loc=1:14)",
                 "left: BinaryExpr(op='+', loc=1:15)",
                 "left: IntLiteral(value=1, loc=1:15)",
                 "expr: PostfixExpr(op='++', loc=2:25)",
                 "operand: IndexExpr(loc=2:25)",
                 "array: Identifier(name='a', loc=2:26)",
                 "expr: AssignExpr(loc=2:35)",
                 "target: Identifier(name='a', loc=2:36)",
             }) {
            check(tree.str().find(line) != std::string::npos,
                  std::string("parentheses: no ") + line);
        }
        check(!diagnostics.hasErrors(), "parentheses: no errors");
    }

    // The limits. Each of these programs is correct, but too big: it gives
    // exactly one error, which names the limit.
    std::string chain = "x: integer = 1";
    for (int i = 0; i < 2000; i++) {
        chain += "+1";
    }
    std::string assignments = "f: function void () = { ";
    for (int i = 0; i < 300; i++) {
        assignments += "a = ";
    }
    const std::vector<std::pair<std::string, std::string>> limits = {
        {"x: integer = " + std::string(300, '(') + "1" + std::string(300, ')') + ";",
         "the program is nested too deeply"},
        {chain + ";", "the expression is too long"},
        // Inside a block, so that a '}' is the last token of the file.
        {assignments + "1; }", "the program is nested too deeply"},
    };
    for (const auto& [source, message] : limits) {
        DiagnosticList diagnostics;
        parse(source, diagnostics);
        check(diagnostics.items().size() == 1 && diagnostics.items()[0].message == message,
              "limit: " + message);
    }

    // Random input.
    std::mt19937 generator(2026);  // a fixed seed, so that every run tests the same inputs
    for (int i = 0; i < 2000; i++) {
        checkAnyInput(randomSource(generator, i % 150), "random input " + std::to_string(i));
    }

    if (failures == 0) {
        std::cout << "all parser tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
