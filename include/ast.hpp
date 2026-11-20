#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "source_location.hpp"

// The abstract syntax tree. Every node knows where its first token is, and
// has a type field that semantic analysis fills in later (Phase 2).
//
// A node owns its children through std::unique_ptr, so deleting the Program
// deletes the whole tree. Optional parts, such as the else branch of an if,
// are null when they are absent. Required parts are never null: when the
// parser cannot read one, it puts an ErrorExpr, or a TypeNode of kind Error,
// in its place.

struct Type;  // the semantic type, defined in Phase 2
class Visitor;

struct Node {
    SourceLocation loc;    // where the first token of the node is
    Type* type = nullptr;  // filled in by semantic analysis

    virtual ~Node() = default;
    virtual void accept(Visitor& visitor) = 0;
};

struct Expr : Node {};
struct Stmt : Node {};

// A declaration gives a name to something. nameToken is the position of the
// name in the token list; the highlighter uses it to colour that token.
struct Decl : Node {
    std::string name;
    std::size_t nameToken = 0;
};

// ---- Types, as written in the source

enum class TypeKind { Integer, Boolean, Char, String, Void, Array, Function, Error };

struct Param;

struct TypeNode : Node {
    TypeKind kind = TypeKind::Integer;
    std::size_t token = 0;                       // position of its keyword in the token list
    std::unique_ptr<TypeNode> elementType;       // Array: the type of the elements
    std::unique_ptr<Expr> size;                  // Array: the size, null in "array []"
    std::unique_ptr<TypeNode> returnType;        // Function: the type it returns
    std::vector<std::unique_ptr<Param>> params;  // Function: the parameters
    void accept(Visitor& visitor) override;
};

// ---- Expressions

struct IntLiteral : Expr {
    std::int64_t value = 0;
    void accept(Visitor& visitor) override;
};

struct BoolLiteral : Expr {
    bool value = false;
    void accept(Visitor& visitor) override;
};

struct CharLiteral : Expr {
    char value = 0;
    void accept(Visitor& visitor) override;
};

struct StringLiteral : Expr {
    std::string value;  // without quotes, escapes resolved
    void accept(Visitor& visitor) override;
};

// A name used in an expression, such as a variable.
struct Identifier : Expr {
    std::string name;
    std::size_t token = 0;  // position of the name in the token list
    void accept(Visitor& visitor) override;
};

// -x or !x
struct UnaryExpr : Expr {
    std::string op;
    std::unique_ptr<Expr> operand;
    void accept(Visitor& visitor) override;
};

// x++ or x--
struct PostfixExpr : Expr {
    std::string op;
    std::unique_ptr<Expr> operand;
    void accept(Visitor& visitor) override;
};

struct BinaryExpr : Expr {
    std::string op;
    std::unique_ptr<Expr> left;
    std::unique_ptr<Expr> right;
    void accept(Visitor& visitor) override;
};

struct AssignExpr : Expr {
    std::unique_ptr<Expr> target;  // a variable or an array element
    std::unique_ptr<Expr> value;
    void accept(Visitor& visitor) override;
};

struct CallExpr : Expr {
    std::string callee;  // B-Minor calls functions only by name
    std::size_t calleeToken = 0;
    std::vector<std::unique_ptr<Expr>> args;
    void accept(Visitor& visitor) override;
};

// array[index]
struct IndexExpr : Expr {
    std::unique_ptr<Expr> array;
    std::unique_ptr<Expr> index;
    void accept(Visitor& visitor) override;
};

// {1, 2, 3}, the initializer of an array
struct ArrayInit : Expr {
    std::vector<std::unique_ptr<Expr>> elements;
    void accept(Visitor& visitor) override;
};

// Stands for an expression that could not be parsed.
struct ErrorExpr : Expr {
    void accept(Visitor& visitor) override;
};

// ---- Statements

struct BlockStmt : Stmt {
    std::vector<std::unique_ptr<Stmt>> statements;
    void accept(Visitor& visitor) override;
};

struct IfStmt : Stmt {
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> thenBranch;
    std::unique_ptr<Stmt> elseBranch;  // null without else
    void accept(Visitor& visitor) override;
};

struct ForStmt : Stmt {
    std::unique_ptr<Expr> init;       // each of the three parts may be null
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Expr> step;
    std::unique_ptr<Stmt> body;
    void accept(Visitor& visitor) override;
};

struct ReturnStmt : Stmt {
    std::unique_ptr<Expr> value;  // null in "return;"
    void accept(Visitor& visitor) override;
};

struct PrintStmt : Stmt {
    std::vector<std::unique_ptr<Expr>> values;
    void accept(Visitor& visitor) override;
};

struct ExprStmt : Stmt {
    std::unique_ptr<Expr> expr;
    void accept(Visitor& visitor) override;
};

// A declaration inside a block, such as a local variable.
struct DeclStmt : Stmt {
    std::unique_ptr<Decl> decl;
    void accept(Visitor& visitor) override;
};

// ---- Declarations

struct VarDecl : Decl {
    std::unique_ptr<TypeNode> typeNode;
    std::unique_ptr<Expr> init;  // null without "= value"
    void accept(Visitor& visitor) override;
};

struct Param : Decl {
    std::unique_ptr<TypeNode> typeNode;
    void accept(Visitor& visitor) override;
};

struct FuncDecl : Decl {
    std::unique_ptr<TypeNode> typeNode;  // kind Function, with the parameters
    std::unique_ptr<BlockStmt> body;     // null for a prototype
    void accept(Visitor& visitor) override;
};

struct Program : Node {
    std::vector<std::unique_ptr<Decl>> declarations;
    void accept(Visitor& visitor) override;
};

// A pass over the tree, such as printing or type checking, implements one
// visit function for each kind of node. node.accept(visitor) calls the one
// that matches the node's class.
class Visitor {
public:
    virtual ~Visitor() = default;

    virtual void visit(TypeNode& node) = 0;
    virtual void visit(IntLiteral& node) = 0;
    virtual void visit(BoolLiteral& node) = 0;
    virtual void visit(CharLiteral& node) = 0;
    virtual void visit(StringLiteral& node) = 0;
    virtual void visit(Identifier& node) = 0;
    virtual void visit(UnaryExpr& node) = 0;
    virtual void visit(PostfixExpr& node) = 0;
    virtual void visit(BinaryExpr& node) = 0;
    virtual void visit(AssignExpr& node) = 0;
    virtual void visit(CallExpr& node) = 0;
    virtual void visit(IndexExpr& node) = 0;
    virtual void visit(ArrayInit& node) = 0;
    virtual void visit(ErrorExpr& node) = 0;
    virtual void visit(BlockStmt& node) = 0;
    virtual void visit(IfStmt& node) = 0;
    virtual void visit(ForStmt& node) = 0;
    virtual void visit(ReturnStmt& node) = 0;
    virtual void visit(PrintStmt& node) = 0;
    virtual void visit(ExprStmt& node) = 0;
    virtual void visit(DeclStmt& node) = 0;
    virtual void visit(VarDecl& node) = 0;
    virtual void visit(Param& node) = 0;
    virtual void visit(FuncDecl& node) = 0;
    virtual void visit(Program& node) = 0;
};

// A Visitor that goes through the whole tree. Each of its visit functions
// only visits the children of the node, in source order. A pass that cares
// about a few kinds of nodes derives from TreeWalker, overrides just those,
// and calls the TreeWalker version to keep walking into the children.
class TreeWalker : public Visitor {
public:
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

protected:
    // Visits a child; an absent optional child is skipped.
    void walk(Node* node);

    template <typename T>
    void walkAll(const std::vector<std::unique_ptr<T>>& nodes) {
        for (const auto& node : nodes) {
            walk(node.get());
        }
    }
};
