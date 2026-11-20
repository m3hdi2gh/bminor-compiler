#include "ast_printer.hpp"

namespace {

// A char or string value written with B-Minor escapes, so that line breaks
// and quotes stay visible: 'a', '\n', "say \"hi\"".
std::string quote(const std::string& text, char quoteChar) {
    std::string result(1, quoteChar);
    for (char c : text) {
        if (c == '\n') {
            result += "\\n";
        } else if (c == '\0') {
            result += "\\0";
        } else if (c == '\\' || c == quoteChar) {
            result += '\\';
            result += c;
        } else {
            result += c;
        }
    }
    result += quoteChar;
    return result;
}

const char* kindName(TypeKind kind) {
    switch (kind) {
        case TypeKind::Integer: return "integer";
        case TypeKind::Boolean: return "boolean";
        case TypeKind::Char: return "char";
        case TypeKind::String: return "string";
        case TypeKind::Void: return "void";
        case TypeKind::Array: return "array";
        case TypeKind::Function: return "function";
        case TypeKind::Error: return "error";
    }
    return "?";
}

}  // namespace

AstPrinter::AstPrinter(std::ostream& out) : out_(out) {}

void AstPrinter::print(Node& root) {
    depth_ = 0;
    label_.clear();
    root.accept(*this);
}

// One line for a node: the field label, the class name, details such as an
// operator or a name, and the location of the node.
void AstPrinter::line(const Node& node, const std::string& name, const std::string& details) {
    out_ << std::string(2 * depth_, ' ');
    if (!label_.empty()) {
        out_ << label_ << ": ";
    }
    out_ << name << '(';
    if (!details.empty()) {
        out_ << details << ", ";
    }
    out_ << "loc=" << node.loc.line << ':' << node.loc.column << ")\n";
}

// Prints a child one level deeper. An absent optional child prints nothing.
void AstPrinter::child(const std::string& label, Node* node) {
    if (node == nullptr) {
        return;
    }
    const std::string parentLabel = label_;
    label_ = label;
    depth_++;
    node->accept(*this);
    depth_--;
    label_ = parentLabel;
}

void AstPrinter::visit(TypeNode& node) {
    line(node, "TypeNode", std::string("kind=") + kindName(node.kind));
    child("size", node.size.get());
    child("element", node.elementType.get());
    child("returns", node.returnType.get());
    children("params", node.params);
}

void AstPrinter::visit(IntLiteral& node) {
    line(node, "IntLiteral", "value=" + std::to_string(node.value));
}

void AstPrinter::visit(BoolLiteral& node) {
    line(node, "BoolLiteral", node.value ? "value=true" : "value=false");
}

void AstPrinter::visit(CharLiteral& node) {
    line(node, "CharLiteral", "value=" + quote(std::string(1, node.value), '\''));
}

void AstPrinter::visit(StringLiteral& node) {
    line(node, "StringLiteral", "value=" + quote(node.value, '"'));
}

void AstPrinter::visit(Identifier& node) {
    line(node, "Identifier", "name='" + node.name + "'");
}

void AstPrinter::visit(UnaryExpr& node) {
    line(node, "UnaryExpr", "op='" + node.op + "'");
    child("operand", node.operand.get());
}

void AstPrinter::visit(PostfixExpr& node) {
    line(node, "PostfixExpr", "op='" + node.op + "'");
    child("operand", node.operand.get());
}

void AstPrinter::visit(BinaryExpr& node) {
    line(node, "BinaryExpr", "op='" + node.op + "'");
    child("left", node.left.get());
    child("right", node.right.get());
}

void AstPrinter::visit(AssignExpr& node) {
    line(node, "AssignExpr", "");
    child("target", node.target.get());
    child("value", node.value.get());
}

void AstPrinter::visit(CallExpr& node) {
    line(node, "CallExpr", "callee='" + node.callee + "'");
    children("args", node.args);
}

void AstPrinter::visit(IndexExpr& node) {
    line(node, "IndexExpr", "");
    child("array", node.array.get());
    child("index", node.index.get());
}

void AstPrinter::visit(ArrayInit& node) {
    line(node, "ArrayInit", "");
    children("elements", node.elements);
}

void AstPrinter::visit(ErrorExpr& node) { line(node, "ErrorExpr", ""); }

void AstPrinter::visit(BlockStmt& node) {
    line(node, "BlockStmt", "");
    children("stmts", node.statements);
}

void AstPrinter::visit(IfStmt& node) {
    line(node, "IfStmt", "");
    child("cond", node.condition.get());
    child("then", node.thenBranch.get());
    child("else", node.elseBranch.get());
}

void AstPrinter::visit(ForStmt& node) {
    line(node, "ForStmt", "");
    child("init", node.init.get());
    child("cond", node.condition.get());
    child("step", node.step.get());
    child("body", node.body.get());
}

void AstPrinter::visit(ReturnStmt& node) {
    line(node, "ReturnStmt", "");
    child("value", node.value.get());
}

void AstPrinter::visit(PrintStmt& node) {
    line(node, "PrintStmt", "");
    children("values", node.values);
}

void AstPrinter::visit(ExprStmt& node) {
    line(node, "ExprStmt", "");
    child("expr", node.expr.get());
}

void AstPrinter::visit(DeclStmt& node) {
    line(node, "DeclStmt", "");
    child("decl", node.decl.get());
}

void AstPrinter::visit(VarDecl& node) {
    line(node, "VarDecl", "name='" + node.name + "'");
    child("type", node.typeNode.get());
    child("init", node.init.get());
}

void AstPrinter::visit(Param& node) {
    line(node, "Param", "name='" + node.name + "'");
    child("type", node.typeNode.get());
}

void AstPrinter::visit(FuncDecl& node) {
    line(node, "FuncDecl", "name='" + node.name + "'");
    child("type", node.typeNode.get());
    child("body", node.body.get());
}

void AstPrinter::visit(Program& node) {
    line(node, "Program", "");
    children("decls", node.declarations);
}
