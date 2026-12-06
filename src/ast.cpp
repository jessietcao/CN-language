#include "ast.h"
#include "unicode.h"   // u32_to_utf8
#include <iostream>
#include <sstream>

static std::string u8(const std::u32string& s) { return u32_to_utf8(s); }
static std::string pad(int indent) { return std::string(indent * 2, ' '); }

std::string typeName(TokenType t) {
    switch (t) {
        case TokenType::KW_INT:    return "整数";
        case TokenType::KW_DOUBLE: return "小数";
        case TokenType::KW_CHAR:   return "字";
        case TokenType::KW_STRING: return "字符串";
        case TokenType::KW_BOOL:   return "是非";
        case TokenType::KW_VOID:   return "空";
        default:                   return "?";
    }
}

std::string opSymbol(TokenType t) {
    switch (t) {
        case TokenType::PLUS:          return "+";
        case TokenType::MINUS:         return "-";
        case TokenType::STAR:          return "*";
        case TokenType::SLASH:         return "/";
        case TokenType::LESS:          return "<";
        case TokenType::GREATER:       return ">";
        case TokenType::LESS_EQUAL:    return "<=";
        case TokenType::GREATER_EQUAL: return ">=";
        case TokenType::EQUAL_EQUAL:   return "==";
        case TokenType::NOT_EQUAL:     return "!=";
        case TokenType::PLUS_PLUS:     return "++";
        case TokenType::MINUS_MINUS:   return "--";
        default:                       return "?";
    }
}

// ---------- Expressions: one-line S-expressions ----------

std::string IntLiteral::str() const    { return std::to_string(value); }
std::string DoubleLiteral::str() const { std::ostringstream o; o << value; return o.str(); }
std::string StringLiteral::str() const { return "\"" + u8(value) + "\""; }
std::string CharLiteral::str() const   { return "'" + u8(value) + "'"; }
std::string BoolLiteral::str() const   { return value ? "真" : "假"; }
std::string NullLiteral::str() const   { return "无"; }
std::string VarRef::str() const        { return u8(name); }
std::string UnaryExpr::str() const     { return "(" + opSymbol(op) + " " + operand->str() + ")"; }
std::string BinaryExpr::str() const {
    return "(" + opSymbol(op) + " " + left->str() + " " + right->str() + ")";
}
std::string CallExpr::str() const {
    std::string s = "(call " + u8(callee);
    for (const auto& a : args) s += " " + a->str();
    return s + ")";
}

// ---------- Statements: indented tree ----------

void Block::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Block\n";
    for (const auto& s : stmts) s->print(os, indent + 1);
}

void VarDecl::print(std::ostream& os, int indent) const {
    os << pad(indent) << "VarDecl " << typeName(type) << " " << u8(name);
    if (init) os << " = " << init->str();
    os << "\n";
}

void AssignStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Assign " << u8(name) << " = " << value->str() << "\n";
}

void IncDecStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "IncDec " << u8(name) << " " << opSymbol(op) << "\n";
}

void IfStmt::print(std::ostream& os, int indent) const {
    for (size_t i = 0; i < branches.size(); i++) {
        os << pad(indent) << (i == 0 ? "If " : "Elif ") << branches[i].cond->str() << "\n";
        branches[i].block->print(os, indent + 1);
    }
    if (elseBlock) {
        os << pad(indent) << "Else\n";
        elseBlock->print(os, indent + 1);
    }
}

void WhileStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "While " << cond->str() << "\n";
    body->print(os, indent + 1);
}

void ForStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "For\n";
    os << pad(indent + 1) << "Init\n";
    if (init) init->print(os, indent + 2); else os << pad(indent + 2) << "(none)\n";
    os << pad(indent + 1) << "Cond " << (cond ? cond->str() : "(none)") << "\n";
    os << pad(indent + 1) << "Step\n";
    if (step) step->print(os, indent + 2); else os << pad(indent + 2) << "(none)\n";
    body->print(os, indent + 1);
}

void CallStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "CallStmt " << call->str() << "\n";
}

void ReturnStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Return";
    if (value) os << " " << value->str();
    os << "\n";
}

void OutputStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Output " << value->str() << "\n";
}

void InputStmt::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Input " << u8(name) << "\n";
}

// ---------- Top level ----------

void Function::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Function " << typeName(returnType) << " " << u8(name) << "(";
    for (size_t i = 0; i < params.size(); i++) {
        if (i) os << ", ";
        os << typeName(params[i].type) << " " << u8(params[i].name);
    }
    os << ")\n";
    body->print(os, indent + 1);
}

void Program::print(std::ostream& os, int indent) const {
    os << pad(indent) << "Program\n";
    for (const auto& f : functions) f.print(os, indent + 1);
}