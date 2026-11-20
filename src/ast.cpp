#include "ast.hpp"

// Each node calls the visit function for its own class. This is how a
// Visitor finds out which kind of node it has been given.

void TypeNode::accept(Visitor& visitor) { visitor.visit(*this); }
void IntLiteral::accept(Visitor& visitor) { visitor.visit(*this); }
void BoolLiteral::accept(Visitor& visitor) { visitor.visit(*this); }
void CharLiteral::accept(Visitor& visitor) { visitor.visit(*this); }
void StringLiteral::accept(Visitor& visitor) { visitor.visit(*this); }
void Identifier::accept(Visitor& visitor) { visitor.visit(*this); }
void UnaryExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void PostfixExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void BinaryExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void AssignExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void CallExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void IndexExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void ArrayInit::accept(Visitor& visitor) { visitor.visit(*this); }
void ErrorExpr::accept(Visitor& visitor) { visitor.visit(*this); }
void BlockStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void IfStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void ForStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void ReturnStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void PrintStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void ExprStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void DeclStmt::accept(Visitor& visitor) { visitor.visit(*this); }
void VarDecl::accept(Visitor& visitor) { visitor.visit(*this); }
void Param::accept(Visitor& visitor) { visitor.visit(*this); }
void FuncDecl::accept(Visitor& visitor) { visitor.visit(*this); }
void Program::accept(Visitor& visitor) { visitor.visit(*this); }

// ---- TreeWalker: visits the children of each node, in source order.

void TreeWalker::walk(Node* node) {
    if (node != nullptr) {
        node->accept(*this);
    }
}

void TreeWalker::visit(TypeNode& node) {
    walk(node.size.get());
    walk(node.elementType.get());
    walk(node.returnType.get());
    walkAll(node.params);
}

void TreeWalker::visit(IntLiteral&) {}
void TreeWalker::visit(BoolLiteral&) {}
void TreeWalker::visit(CharLiteral&) {}
void TreeWalker::visit(StringLiteral&) {}
void TreeWalker::visit(Identifier&) {}
void TreeWalker::visit(ErrorExpr&) {}

void TreeWalker::visit(UnaryExpr& node) { walk(node.operand.get()); }
void TreeWalker::visit(PostfixExpr& node) { walk(node.operand.get()); }

void TreeWalker::visit(BinaryExpr& node) {
    walk(node.left.get());
    walk(node.right.get());
}

void TreeWalker::visit(AssignExpr& node) {
    walk(node.target.get());
    walk(node.value.get());
}

void TreeWalker::visit(CallExpr& node) { walkAll(node.args); }

void TreeWalker::visit(IndexExpr& node) {
    walk(node.array.get());
    walk(node.index.get());
}

void TreeWalker::visit(ArrayInit& node) { walkAll(node.elements); }
void TreeWalker::visit(BlockStmt& node) { walkAll(node.statements); }

void TreeWalker::visit(IfStmt& node) {
    walk(node.condition.get());
    walk(node.thenBranch.get());
    walk(node.elseBranch.get());
}

void TreeWalker::visit(ForStmt& node) {
    walk(node.init.get());
    walk(node.condition.get());
    walk(node.step.get());
    walk(node.body.get());
}

void TreeWalker::visit(ReturnStmt& node) { walk(node.value.get()); }
void TreeWalker::visit(PrintStmt& node) { walkAll(node.values); }
void TreeWalker::visit(ExprStmt& node) { walk(node.expr.get()); }
void TreeWalker::visit(DeclStmt& node) { walk(node.decl.get()); }

void TreeWalker::visit(VarDecl& node) {
    walk(node.typeNode.get());
    walk(node.init.get());
}

void TreeWalker::visit(Param& node) { walk(node.typeNode.get()); }

void TreeWalker::visit(FuncDecl& node) {
    walk(node.typeNode.get());
    walk(node.body.get());
}

void TreeWalker::visit(Program& node) { walkAll(node.declarations); }
