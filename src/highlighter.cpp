#include "highlighter.hpp"

#include <algorithm>
#include <cstddef>

namespace {

// The category a token gets from its type alone.
Category categoryOf(const Token& token) {
    if (token.malformed) {
        return Category::Error;
    }
    switch (token.type) {
        case TokenType::Keyword: return Category::Keyword;
        case TokenType::Identifier: return Category::Variable;
        case TokenType::Integer: return Category::Number;
        case TokenType::Boolean: return Category::Boolean;
        case TokenType::Char:
        case TokenType::String: return Category::Text;
        case TokenType::Operator:
        case TokenType::Assign: return Category::Operator;
        case TokenType::Comment: return Category::Comment;
        case TokenType::Invalid: return Category::Error;
        default: return Category::Plain;
    }
}

// Walks the tree and colours each name by the node it belongs to: the name
// of a FuncDecl and the callee of a CallExpr are functions; the names of
// VarDecl and Param nodes, and every Identifier, are variables. The atomic
// types and void get the type colour. Table 1 lists function among the
// keywords, so function, and array with it, keep the keyword colour.
class NameColourer : public TreeWalker {
public:
    explicit NameColourer(std::vector<Category>& categories) : categories_(categories) {}

    void visit(FuncDecl& node) override {
        set(node.nameToken, Category::Function);
        TreeWalker::visit(node);
    }

    void visit(CallExpr& node) override {
        if (!node.callee.empty()) {
            set(node.calleeToken, Category::Function);
        }
        TreeWalker::visit(node);
    }

    void visit(VarDecl& node) override {
        set(node.nameToken, Category::Variable);
        TreeWalker::visit(node);
    }

    void visit(Param& node) override {
        set(node.nameToken, Category::Variable);
        TreeWalker::visit(node);
    }

    void visit(Identifier& node) override { set(node.token, Category::Variable); }

    void visit(TypeNode& node) override {
        if (node.kind != TypeKind::Array && node.kind != TypeKind::Function &&
            node.kind != TypeKind::Error) {
            set(node.token, Category::TypeName);
        }
        TreeWalker::visit(node);
    }

private:
    // A token with an error keeps the error colour.
    void set(std::size_t token, Category category) {
        if (token < categories_.size() && categories_[token] != Category::Error) {
            categories_[token] = category;
        }
    }

    std::vector<Category>& categories_;
};

// Gives the Error category to the token that starts where an error was
// reported, if there is one.
void markError(const std::vector<Token>& tokens, const SourceLocation& loc,
               std::vector<Category>& categories) {
    // The tokens are in source order, so a binary search finds the first one
    // that does not start before loc.
    const auto startsBefore = [](const Token& token, const SourceLocation& where) {
        return token.loc.line < where.line ||
               (token.loc.line == where.line && token.loc.column < where.column);
    };
    const auto found = std::lower_bound(tokens.begin(), tokens.end(), loc, startsBefore);
    if (found != tokens.end() && found->loc.line == loc.line && found->loc.column == loc.column) {
        categories[static_cast<std::size_t>(found - tokens.begin())] = Category::Error;
    }
}

}  // namespace

std::vector<Category> classifyTokens(const std::vector<Token>& tokens, Program& program,
                                     const DiagnosticList& diagnostics) {
    std::vector<Category> categories;
    categories.reserve(tokens.size());
    for (const Token& token : tokens) {
        categories.push_back(categoryOf(token));
    }

    NameColourer colourer(categories);
    program.accept(colourer);

    for (const Diagnostic& diagnostic : diagnostics.items()) {
        markError(tokens, diagnostic.loc, categories);
    }
    return categories;
}
