#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "ast.hpp"
#include "diagnostics.hpp"
#include "token.hpp"

// Builds the syntax tree from the tokens, following docs/grammar.md: there is
// one parse function for each grammar rule, and its comment repeats the rule.
//
// The parser skips COMMENT tokens, and INVALID tokens too, because the lexer
// has already reported them. Token positions stored in the tree, such as
// Identifier::token, are positions in the full token list, so that the
// highlighter can find those tokens again.
class Parser {
public:
    // The token list must end with an EndOfFile token, as Lexer::tokenize()
    // guarantees.
    Parser(const std::vector<Token>& tokens, DiagnosticList& diagnostics);

    std::unique_ptr<Program> parseProgram();

private:
    // Declarations and types
    std::unique_ptr<Decl> parseDeclaration();
    std::unique_ptr<Decl> parseDeclRest(const Token& name, std::size_t nameToken);
    std::unique_ptr<BlockStmt> parseFunctionRest();
    std::unique_ptr<Expr> parseInitializer();
    std::unique_ptr<Expr> parseArrayInit();
    std::unique_ptr<TypeNode> parseType();
    std::unique_ptr<TypeNode> parseValueType();
    std::unique_ptr<TypeNode> parseFunctionType();
    std::vector<std::unique_ptr<Param>> parseParams();
    std::unique_ptr<Param> parseParam();

    // Statements
    std::unique_ptr<BlockStmt> parseBlock();
    std::unique_ptr<Stmt> parseStatement();
    std::unique_ptr<Stmt> parseIf();
    std::unique_ptr<Stmt> parseFor();
    std::unique_ptr<Stmt> parseReturn();
    std::unique_ptr<Stmt> parsePrint();
    std::unique_ptr<Stmt> parseExprStmt();
    std::vector<std::unique_ptr<Expr>> parseExprList();

    // Expressions, from the lowest precedence to the highest
    std::unique_ptr<Expr> parseExpression();
    std::unique_ptr<Expr> parseLogicalOr();
    std::unique_ptr<Expr> parseLogicalAnd();
    std::unique_ptr<Expr> parseEquality();
    std::unique_ptr<Expr> parseRelational();
    std::unique_ptr<Expr> parseAdditive();
    std::unique_ptr<Expr> parseMultiplicative();
    std::unique_ptr<Expr> parseExponent();
    std::unique_ptr<Expr> parseUnary();
    std::unique_ptr<Expr> parsePostfix();
    std::unique_ptr<Expr> parsePrimary();

    // Reading tokens
    const Token& peek() const;      // the next token
    const Token& peekNext() const;  // the token after it
    std::size_t position() const;   // position of the next token in the full list
    bool atEnd() const;
    const Token& advance();
    bool check(TokenType type) const;
    bool checkKeyword(const char* word) const;
    bool checkOperator(const char* op) const;
    bool match(TokenType type);
    bool matchKeyword(const char* word);
    bool expect(TokenType type, const char* text);

    // Errors
    [[noreturn]] void error(const std::string& message);
    void errorAt(const SourceLocation& loc, const std::string& message);

    const std::vector<Token>& tokens_;
    DiagnosticList& diagnostics_;
    std::vector<std::size_t> significant_;  // positions of the tokens the parser reads
    std::size_t current_ = 0;               // index into significant_ of the next token
};
