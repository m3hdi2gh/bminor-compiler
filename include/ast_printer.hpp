#pragma once

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "ast.hpp"

// Prints the tree as indented text, one node per line, in the style of the
// example on page 12 of the project statement:
//
//   ReturnStmt(loc=3:5)
//     value: BinaryExpr(op='*', loc=3:12)
//       left: Identifier(name='n', loc=3:12)
//       right: CallExpr(callee='factorial', loc=3:16)
//
// Each child is printed two spaces deeper than its parent, after the name of
// the field that holds it.
class AstPrinter : public Visitor {
public:
    explicit AstPrinter(std::ostream& out);

    void print(Node& root);

    void visit(TypeNode& node) override;
    void visit(IntLiteral& node) override;
    void visit(BoolLiteral& node) override;
    void visit(CharLiteral& node) override;
    void visit(StringLiteral& node) override;
    void visit(Identifier& node) override;
    void visit(UnaryExpr& node) override;
    void visit(PostfixExpr& node) override;
    void visit(BinaryExpr& node) override;
    void visit(AssignExpr& node) override;
    void visit(CallExpr& node) override;
    void visit(IndexExpr& node) override;
    void visit(ArrayInit& node) override;
    void visit(ErrorExpr& node) override;
    void visit(BlockStmt& node) override;
    void visit(IfStmt& node) override;
    void visit(ForStmt& node) override;
    void visit(ReturnStmt& node) override;
    void visit(PrintStmt& node) override;
    void visit(ExprStmt& node) override;
    void visit(DeclStmt& node) override;
    void visit(VarDecl& node) override;
    void visit(Param& node) override;
    void visit(FuncDecl& node) override;
    void visit(Program& node) override;

private:
    void line(const Node& node, const std::string& name, const std::string& details);
    void child(const std::string& label, Node* node);

    // Prints the nodes of a list with the labels label[0], label[1], ...
    template <typename T>
    void children(const std::string& label, const std::vector<std::unique_ptr<T>>& nodes) {
        for (std::size_t i = 0; i < nodes.size(); i++) {
            child(label + "[" + std::to_string(i) + "]", nodes[i].get());
        }
    }

    std::ostream& out_;
    int depth_ = 0;
    std::string label_;  // the field name printed before the next node
};
