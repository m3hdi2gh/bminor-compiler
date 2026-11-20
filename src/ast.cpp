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
