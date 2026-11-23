#include "parser.hpp"

#include <utility>

namespace {

// Limits, like the ones every C compiler has. Deeper nesting, or a longer
// chain of operators such as 1+1+...+1, is reported as an error, so that
// hostile input cannot build a tree so deep that the recursive functions
// working on it overflow the call stack. Real programs stay far below both.
const int kMaxDepth = 200;
const int kMaxChain = 1000;

// Raises the parser's depth counter while a parse function runs, and lowers
// it again when the function returns.
class DepthGuard {
public:
    explicit DepthGuard(int& depth) : depth_(depth) { depth_++; }
    ~DepthGuard() { depth_--; }
    DepthGuard(const DepthGuard&) = delete;
    DepthGuard& operator=(const DepthGuard&) = delete;

private:
    int& depth_;
};

// How a token is named in an error message.
std::string describe(const Token& token) {
    if (token.type == TokenType::EndOfFile) {
        return "end of file";
    }
    return "'" + token.lexeme + "'";
}

// `start` is the position of the first token of the left operand, which is
// where the binary node starts. For (a + b) * c that is the parenthesis.
std::unique_ptr<Expr> makeBinary(const SourceLocation& start, const std::string& op,
                                 std::unique_ptr<Expr> left, std::unique_ptr<Expr> right) {
    auto node = std::make_unique<BinaryExpr>();
    node->loc = start;
    node->op = op;
    node->left = std::move(left);
    node->right = std::move(right);
    return node;
}

}  // namespace

Parser::Parser(const std::vector<Token>& tokens, DiagnosticList& diagnostics)
    : tokens_(tokens), diagnostics_(diagnostics) {
    // A token is marked when it, or a token just before it, has a lexical
    // error (a skipped INVALID token included).
    bool lexicalError = false;
    for (std::size_t i = 0; i < tokens.size(); i++) {
        lexicalError = lexicalError || tokens[i].malformed;
        if (tokens[i].type != TokenType::Comment && tokens[i].type != TokenType::Invalid) {
            significant_.push_back(i);
            afterLexicalError_.push_back(lexicalError);
            lexicalError = tokens[i].malformed;
        }
    }
}

// ---- Declarations and types

// program ⇐ { declaration } EOF
std::unique_ptr<Program> Parser::parseProgram() {
    auto program = std::make_unique<Program>();
    program->loc = peek().loc;
    while (!atEnd()) {
        std::unique_ptr<Decl> decl = parseDeclaration();
        if (decl) {
            program->declarations.push_back(std::move(decl));
        }
        if (panicking_) {
            skipToDeclaration();
        }
    }
    return program;
}

// declaration ⇐ IDENT ":" decl_rest
// Returns null if there is no declaration here at all.
std::unique_ptr<Decl> Parser::parseDeclaration() {
    if (!check(TokenType::Identifier)) {
        error("expected declaration, got " + describe(peek()));
        return nullptr;
    }
    const std::size_t nameToken = position();
    const Token& name = advance();
    expect(TokenType::Colon, ":");
    return parseDeclRest(name, nameToken);
}

// decl_rest ⇐ function_type function_rest
//           | value_type [ "=" initializer ] ";"
// The keyword "function" decides which one it is.
std::unique_ptr<Decl> Parser::parseDeclRest(const Token& name, std::size_t nameToken) {
    if (checkKeyword("function")) {
        auto decl = std::make_unique<FuncDecl>();
        decl->loc = name.loc;
        decl->name = name.lexeme;
        decl->nameToken = nameToken;
        decl->typeNode = parseFunctionType();
        decl->body = parseFunctionRest();
        return decl;
    }
    auto decl = std::make_unique<VarDecl>();
    decl->loc = name.loc;
    decl->name = name.lexeme;
    decl->nameToken = nameToken;
    decl->typeNode = parseValueType();
    if (match(TokenType::Assign)) {
        decl->init = parseInitializer();
    }
    expect(TokenType::Semicolon, ";");
    return decl;
}

// function_rest ⇐ ";" | "=" block
// A prototype has no body, so it returns null.
std::unique_ptr<BlockStmt> Parser::parseFunctionRest() {
    if (match(TokenType::Semicolon)) {
        return nullptr;
    }
    if (match(TokenType::Assign)) {
        return parseBlock();
    }
    if (check(TokenType::LBrace)) {
        error("missing '=' before '{'");  // the body is still read
        return parseBlock();
    }
    error("missing ';' before " + describe(peek()));  // a prototype without its ';'
    return nullptr;
}

// initializer ⇐ expression | array_init
std::unique_ptr<Expr> Parser::parseInitializer() {
    const DepthGuard guard(depth_);
    if (tooDeep()) {
        return errorExpr();
    }
    if (check(TokenType::LBrace)) {
        return parseArrayInit();
    }
    return parseExpression();
}

// array_init ⇐ "{" initializer { "," initializer } "}"
std::unique_ptr<Expr> Parser::parseArrayInit() {
    auto init = std::make_unique<ArrayInit>();
    init->loc = peek().loc;
    expect(TokenType::LBrace, "{");
    do {
        init->elements.push_back(parseInitializer());
    } while (match(TokenType::Comma));
    expect(TokenType::RBrace, "}");
    return init;
}

// type ⇐ value_type | function_type
std::unique_ptr<TypeNode> Parser::parseType() {
    const DepthGuard guard(depth_);
    if (tooDeep()) {
        auto type = std::make_unique<TypeNode>();
        type->loc = peek().loc;
        type->kind = TypeKind::Error;
        return type;
    }
    if (checkKeyword("function")) {
        return parseFunctionType();
    }
    return parseValueType();
}

// value_type ⇐ "integer" | "boolean" | "char" | "string" | "void"
//            | "array" "[" [ expression ] "]" type
std::unique_ptr<TypeNode> Parser::parseValueType() {
    auto type = std::make_unique<TypeNode>();
    type->loc = peek().loc;
    type->token = position();
    if (matchKeyword("integer")) {
        type->kind = TypeKind::Integer;
    } else if (matchKeyword("boolean")) {
        type->kind = TypeKind::Boolean;
    } else if (matchKeyword("char")) {
        type->kind = TypeKind::Char;
    } else if (matchKeyword("string")) {
        type->kind = TypeKind::String;
    } else if (matchKeyword("void")) {
        type->kind = TypeKind::Void;
    } else if (matchKeyword("array")) {
        type->kind = TypeKind::Array;
        expect(TokenType::LBracket, "[");
        if (!check(TokenType::RBracket)) {
            type->size = parseExpression();
        }
        expect(TokenType::RBracket, "]");
        type->elementType = parseType();
    } else {
        error("expected type, got " + describe(peek()));
        type->kind = TypeKind::Error;
    }
    return type;
}

// function_type ⇐ "function" type "(" [ params ] ")"
std::unique_ptr<TypeNode> Parser::parseFunctionType() {
    auto type = std::make_unique<TypeNode>();
    type->loc = peek().loc;
    type->token = position();
    type->kind = TypeKind::Function;
    advance();  // "function"
    type->returnType = parseType();
    expect(TokenType::LParen, "(");
    if (!check(TokenType::RParen)) {
        type->params = parseParams();
    }
    expect(TokenType::RParen, ")");
    return type;
}

// params ⇐ param { "," param }
std::vector<std::unique_ptr<Param>> Parser::parseParams() {
    std::vector<std::unique_ptr<Param>> params;
    do {
        std::unique_ptr<Param> param = parseParam();
        if (param) {
            params.push_back(std::move(param));
        }
    } while (match(TokenType::Comma));
    return params;
}

// param ⇐ IDENT ":" type
// Returns null if there is no parameter name here.
std::unique_ptr<Param> Parser::parseParam() {
    if (!check(TokenType::Identifier)) {
        error("expected parameter name, got " + describe(peek()));
        return nullptr;
    }
    auto param = std::make_unique<Param>();
    param->loc = peek().loc;
    param->nameToken = position();
    param->name = advance().lexeme;
    expect(TokenType::Colon, ":");
    param->typeNode = parseType();
    return param;
}

// ---- Statements

// block ⇐ "{" { statement } "}"
std::unique_ptr<BlockStmt> Parser::parseBlock() {
    auto block = std::make_unique<BlockStmt>();
    block->loc = peek().loc;
    if (!expect(TokenType::LBrace, "{")) {
        return block;  // there is no block here at all
    }
    while (!check(TokenType::RBrace) && !atEnd()) {
        const std::size_t start = current_;
        std::unique_ptr<Stmt> stmt = parseStatement();
        if (current_ == start) {
            // Nothing could be read: skip the token that is in the way, so
            // that the loop always moves on.
            advance();
        } else {
            block->statements.push_back(std::move(stmt));
        }
        if (panicking_) {
            skipToStatement();
        }
    }
    expect(TokenType::RBrace, "}");
    return block;
}

// statement ⇐ declaration | if_stmt | for_stmt | return_stmt
//           | print_stmt | block | expr_stmt
// An identifier followed by ':' begins a declaration. This is the only
// place where the parser looks two tokens ahead (docs/grammar.md, section 7).
std::unique_ptr<Stmt> Parser::parseStatement() {
    const DepthGuard guard(depth_);
    if (tooDeep()) {
        auto stmt = std::make_unique<ExprStmt>();
        stmt->loc = peek().loc;
        stmt->expr = errorExpr();
        return stmt;
    }
    if (startsDeclaration()) {
        auto stmt = std::make_unique<DeclStmt>();
        stmt->loc = peek().loc;
        stmt->decl = parseDeclaration();
        return stmt;
    }
    if (checkKeyword("if")) {
        return parseIf();
    }
    if (checkKeyword("for")) {
        return parseFor();
    }
    if (checkKeyword("while")) {
        return parseWhile();
    }
    if (checkKeyword("return")) {
        return parseReturn();
    }
    if (checkKeyword("print")) {
        return parsePrint();
    }
    if (check(TokenType::LBrace)) {
        return parseBlock();
    }
    return parseExprStmt();
}

// if_stmt ⇐ "if" "(" expression ")" statement [ "else" statement ]
// An else is taken as soon as it is seen, so it belongs to the nearest if
// that has none yet (the dangling else, docs/grammar.md, section 7).
std::unique_ptr<Stmt> Parser::parseIf() {
    auto stmt = std::make_unique<IfStmt>();
    stmt->loc = advance().loc;  // "if"
    expect(TokenType::LParen, "(");
    stmt->condition = parseExpression();
    expect(TokenType::RParen, ")");
    stmt->thenBranch = parseStatement();
    if (matchKeyword("else")) {
        stmt->elseBranch = parseStatement();
    }
    return stmt;
}

// for_stmt ⇐ "for" "(" [ expression ] ";" [ expression ] ";" [ expression ] ")"
//              statement
std::unique_ptr<Stmt> Parser::parseFor() {
    auto stmt = std::make_unique<ForStmt>();
    stmt->loc = advance().loc;  // "for"
    expect(TokenType::LParen, "(");
    if (!check(TokenType::Semicolon)) {
        stmt->init = parseExpression();
    }
    expect(TokenType::Semicolon, ";");
    if (!check(TokenType::Semicolon)) {
        stmt->condition = parseExpression();
    }
    expect(TokenType::Semicolon, ";");
    if (!check(TokenType::RParen)) {
        stmt->step = parseExpression();
    }
    expect(TokenType::RParen, ")");
    stmt->body = parseStatement();
    return stmt;
}

// Not a rule of the grammar: B-Minor has no while loop (slide 18), but a
// program may still contain one. It is reported once and then read like
// for ( ; condition ; ), so that the code after it is parsed normally.
std::unique_ptr<Stmt> Parser::parseWhile() {
    auto stmt = std::make_unique<ForStmt>();
    stmt->loc = advance().loc;  // "while"
    errorAt(stmt->loc, "B-Minor has no while loop; use for ( ; condition ; ) instead");
    expect(TokenType::LParen, "(");
    stmt->condition = parseExpression();
    expect(TokenType::RParen, ")");
    stmt->body = parseStatement();
    return stmt;
}

// return_stmt ⇐ "return" [ expression ] ";"
std::unique_ptr<Stmt> Parser::parseReturn() {
    auto stmt = std::make_unique<ReturnStmt>();
    stmt->loc = advance().loc;  // "return"
    if (!check(TokenType::Semicolon)) {
        stmt->value = parseExpression();
    }
    expect(TokenType::Semicolon, ";");
    return stmt;
}

// print_stmt ⇐ "print" [ expr_list ] ";"
std::unique_ptr<Stmt> Parser::parsePrint() {
    auto stmt = std::make_unique<PrintStmt>();
    stmt->loc = advance().loc;  // "print"
    if (!check(TokenType::Semicolon)) {
        stmt->values = parseExprList();
    }
    expect(TokenType::Semicolon, ";");
    return stmt;
}

// expr_stmt ⇐ expression ";"
std::unique_ptr<Stmt> Parser::parseExprStmt() {
    auto stmt = std::make_unique<ExprStmt>();
    stmt->loc = peek().loc;
    stmt->expr = parseExpression();
    expect(TokenType::Semicolon, ";");
    return stmt;
}

// expr_list ⇐ expression { "," expression }
std::vector<std::unique_ptr<Expr>> Parser::parseExprList() {
    std::vector<std::unique_ptr<Expr>> list;
    do {
        list.push_back(parseExpression());
    } while (match(TokenType::Comma));
    return list;
}

// ---- Expressions

// expression ⇐ logical_or [ "=" expression ]
// Calling parseExpression() again for the right side makes '=' right-
// associative: a = b = c is a = (b = c).
std::unique_ptr<Expr> Parser::parseExpression() {
    const DepthGuard guard(depth_);
    if (tooDeep()) {
        return errorExpr();
    }
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseLogicalOr();
    if (!check(TokenType::Assign)) {
        return left;
    }
    advance();  // "="
    // The grammar allows any expression on the left; only a variable or an
    // array element can really be assigned to.
    if (dynamic_cast<Identifier*>(left.get()) == nullptr &&
        dynamic_cast<IndexExpr*>(left.get()) == nullptr) {
        errorAt(left->loc, "the left side of '=' must be a variable or an array element");
    }
    auto assign = std::make_unique<AssignExpr>();
    assign->loc = start;
    assign->target = std::move(left);
    assign->value = parseExpression();
    return assign;
}

// logical_or ⇐ logical_and { "||" logical_and }
// The loop builds the tree from the left, so the operator is left-associative.
std::unique_ptr<Expr> Parser::parseLogicalOr() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseLogicalAnd();
    int operators = 0;
    while (checkOperator("||")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseLogicalAnd();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// logical_and ⇐ equality { "&&" equality }
std::unique_ptr<Expr> Parser::parseLogicalAnd() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseEquality();
    int operators = 0;
    while (checkOperator("&&")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseEquality();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// equality ⇐ relational { "==" relational | "!=" relational }
std::unique_ptr<Expr> Parser::parseEquality() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseRelational();
    int operators = 0;
    while (checkOperator("==") || checkOperator("!=")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseRelational();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// relational ⇐ additive { "<" additive | "<=" additive | ">" additive | ">=" additive }
std::unique_ptr<Expr> Parser::parseRelational() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseAdditive();
    int operators = 0;
    while (checkOperator("<") || checkOperator("<=") || checkOperator(">") ||
           checkOperator(">=")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseAdditive();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// additive ⇐ multiplicative { "+" multiplicative | "-" multiplicative }
std::unique_ptr<Expr> Parser::parseAdditive() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseMultiplicative();
    int operators = 0;
    while (checkOperator("+") || checkOperator("-")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseMultiplicative();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// multiplicative ⇐ exponent { "*" exponent | "/" exponent | "%" exponent }
std::unique_ptr<Expr> Parser::parseMultiplicative() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseExponent();
    int operators = 0;
    while (checkOperator("*") || checkOperator("/") || checkOperator("%")) {
        if (chainTooLong(operators)) {
            break;
        }
        const std::string op = advance().lexeme;
        std::unique_ptr<Expr> right = parseExponent();
        left = makeBinary(start, op, std::move(left), std::move(right));
    }
    return left;
}

// exponent ⇐ unary [ "^" exponent ]
// The call to parseExponent() on the right makes '^' right-associative:
// 2^3^2 is 2^(3^2).
std::unique_ptr<Expr> Parser::parseExponent() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> left = parseUnary();
    if (!checkOperator("^")) {
        return left;
    }
    const DepthGuard guard(depth_);
    const std::string op = advance().lexeme;
    std::unique_ptr<Expr> right = tooDeep() ? errorExpr() : parseExponent();
    return makeBinary(start, op, std::move(left), std::move(right));
}

// unary ⇐ "-" unary | "!" unary | postfix
std::unique_ptr<Expr> Parser::parseUnary() {
    if (checkOperator("-") || checkOperator("!")) {
        const DepthGuard guard(depth_);
        if (tooDeep()) {
            return errorExpr();
        }
        auto node = std::make_unique<UnaryExpr>();
        node->loc = peek().loc;
        node->op = advance().lexeme;
        node->operand = parseUnary();
        return node;
    }
    return parsePostfix();
}

// postfix ⇐ primary { "[" expression "]" | "(" [ expr_list ] ")" | "++" | "--" }
// Every pass of the loop wraps the expression built so far in a new node.
std::unique_ptr<Expr> Parser::parsePostfix() {
    const SourceLocation& start = peek().loc;
    std::unique_ptr<Expr> expr = parsePrimary();
    int operators = 0;
    while (check(TokenType::LBracket) || check(TokenType::LParen) || checkOperator("++") ||
           checkOperator("--")) {
        if (chainTooLong(operators)) {
            break;
        }
        if (match(TokenType::LBracket)) {
            auto node = std::make_unique<IndexExpr>();
            node->loc = start;
            node->array = std::move(expr);
            node->index = parseExpression();
            expect(TokenType::RBracket, "]");
            expr = std::move(node);
        } else if (match(TokenType::LParen)) {
            auto call = std::make_unique<CallExpr>();
            call->loc = start;
            // B-Minor calls functions only by their name.
            if (auto* name = dynamic_cast<Identifier*>(expr.get())) {
                call->callee = name->name;
                call->calleeToken = name->token;
            } else {
                errorAt(expr->loc, "only a function name can be called");
            }
            if (!check(TokenType::RParen)) {
                call->args = parseExprList();
            }
            expect(TokenType::RParen, ")");
            expr = std::move(call);
        } else {
            auto node = std::make_unique<PostfixExpr>();  // ++ or --
            node->loc = start;
            node->op = advance().lexeme;
            node->operand = std::move(expr);
            expr = std::move(node);
        }
    }
    return expr;
}

// primary ⇐ IDENT | INT | BOOL | CHAR | STRING | "(" expression ")"
// Parentheses only group, so they get no node of their own. A node whose
// first token is the parenthesis still starts there: see makeBinary().
std::unique_ptr<Expr> Parser::parsePrimary() {
    const Token& token = peek();
    switch (token.type) {
        case TokenType::Identifier: {
            auto node = std::make_unique<Identifier>();
            node->loc = token.loc;
            node->name = token.lexeme;
            node->token = position();
            advance();
            return node;
        }
        case TokenType::Integer: {
            auto node = std::make_unique<IntLiteral>();
            node->loc = token.loc;
            node->value = token.intValue;
            advance();
            return node;
        }
        case TokenType::Boolean: {
            auto node = std::make_unique<BoolLiteral>();
            node->loc = token.loc;
            node->value = token.lexeme == "true";
            advance();
            return node;
        }
        case TokenType::Char: {
            auto node = std::make_unique<CharLiteral>();
            node->loc = token.loc;
            node->value = token.charValue;
            advance();
            return node;
        }
        case TokenType::String: {
            auto node = std::make_unique<StringLiteral>();
            node->loc = token.loc;
            node->value = token.stringValue;
            advance();
            return node;
        }
        case TokenType::LParen: {
            advance();
            std::unique_ptr<Expr> inner = parseExpression();
            expect(TokenType::RParen, ")");
            return inner;
        }
        default:
            error("expected expression, got " + describe(token));
            return errorExpr();
    }
}

// ---- Reading tokens

const Token& Parser::peek() const { return tokens_[significant_[current_]]; }

const Token& Parser::peekNext() const {
    const std::size_t next = current_ + 1 < significant_.size() ? current_ + 1 : current_;
    return tokens_[significant_[next]];
}

// The last token read, or the first token if nothing has been read yet.
const Token& Parser::previous() const {
    return tokens_[significant_[current_ > 0 ? current_ - 1 : 0]];
}

std::size_t Parser::position() const { return significant_[current_]; }

bool Parser::atEnd() const { return peek().type == TokenType::EndOfFile; }

// An identifier followed by ':' begins a declaration.
bool Parser::startsDeclaration() const {
    return check(TokenType::Identifier) && peekNext().type == TokenType::Colon;
}

// Reads the next token and returns it. At the end it stays on EOF.
const Token& Parser::advance() {
    const Token& token = peek();
    if (!atEnd()) {
        current_++;
    }
    return token;
}

bool Parser::check(TokenType type) const { return peek().type == type; }

bool Parser::checkKeyword(const char* word) const {
    return peek().type == TokenType::Keyword && peek().lexeme == word;
}

bool Parser::checkOperator(const char* op) const {
    return peek().type == TokenType::Operator && peek().lexeme == op;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

bool Parser::matchKeyword(const char* word) {
    if (!checkKeyword(word)) {
        return false;
    }
    advance();
    return true;
}

// Reads the token that must come next. If it is missing, reports that and
// goes on as if it had been there, without reading anything.
bool Parser::expect(TokenType type, const char* text) {
    if (match(type)) {
        return true;
    }
    error(std::string("missing '") + text + "' before " + describe(peek()));
    return false;
}

// ---- Errors and recovery

// Reports a syntax error at the next token and enters panic mode. Until the
// parser has recovered, further errors are not reported, because they are
// most often caused by the first one. For the same reason an error right
// next to a token that the lexer has already reported is not reported again:
// an unterminated string, for example, has swallowed the ';' after it. And an
// error that repeats the previous one exactly, such as a second missing '}'
// at the end of the file, is reported only once.
void Parser::error(const std::string& message) {
    const std::vector<Diagnostic>& reported = diagnostics_.items();
    const bool repeated = !reported.empty() && reported.back().message == message &&
                          reported.back().loc.line == peek().loc.line &&
                          reported.back().loc.column == peek().loc.column;
    if (!panicking_ && !gaveUp_ && !afterLexicalError_[current_] && !repeated) {
        diagnostics_.error(peek().loc, message);
    }
    panicking_ = true;
}

// Reports an error that does not disturb parsing, such as a wrong
// assignment target. In panic mode it is a likely consequence of the first
// error, so it is not reported.
void Parser::errorAt(const SourceLocation& loc, const std::string& message) {
    if (!panicking_ && !gaveUp_) {
        diagnostics_.error(loc, message);
    }
}

// Stands for an expression that is missing at the next token.
std::unique_ptr<Expr> Parser::errorExpr() {
    auto node = std::make_unique<ErrorExpr>();
    node->loc = peek().loc;
    return node;
}

// True when the parse functions are nested deeper than kMaxDepth.
bool Parser::tooDeep() {
    if (depth_ <= kMaxDepth) {
        return false;
    }
    error("the program is nested too deeply");
    giveUp();
    return true;
}

// Counts the operators of one chain, such as 1+2+3, and is true when the
// chain gets longer than kMaxChain.
bool Parser::chainTooLong(int& operators) {
    if (++operators <= kMaxChain) {
        return false;
    }
    error("the expression is too long");
    giveUp();
    return true;
}

// After a limit is exceeded, the rest of the file is not parsed: every parse
// function then meets the end of the file and returns at once, and no more
// errors are reported, since they would only be about the skipped part.
void Parser::giveUp() {
    current_ = significant_.size() - 1;
    gaveUp_ = true;
}

// Recovery inside a block: skips tokens until just after a ';' or a '}', or
// until a token that can begin a statement: '}', if, for, return, print, or
// the start of a declaration. Then parsing goes on normally.
void Parser::skipToStatement() {
    while (true) {
        const TokenType last = previous().type;
        if (last == TokenType::Semicolon || last == TokenType::RBrace) {
            break;
        }
        if (atEnd()) {
            // The file ends in the middle of the broken statement. There is
            // nothing left to recover, so the parser stays in panic mode and
            // does not report the missing '}'s as well.
            return;
        }
        if (check(TokenType::RBrace) || checkKeyword("if") || checkKeyword("for") ||
            checkKeyword("return") || checkKeyword("print") || startsDeclaration()) {
            break;
        }
        advance();
    }
    panicking_ = false;
}

// Recovery at the top level, where only declarations can come: skips tokens
// until the start of the next declaration or the end of the file.
void Parser::skipToDeclaration() {
    while (!atEnd() && !startsDeclaration()) {
        advance();
    }
    panicking_ = false;
}
