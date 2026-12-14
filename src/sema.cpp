  #include "sema.h"
#include "unicode.h"   // u32_to_utf8
#include "token.h"
#include <string>
#include <unordered_map>
#include <vector>

// ===============================================================
// Type rules this pass enforces (the decisions behind the checks):
//
//  - Five value types: 整数, 小数, 字, 字符串, 是非; plus 空 (void,
//    return type only) and 无 (null, valid only where 字符串 is).
//  - 整数 widens to 小数 implicitly; 小数 never narrows to 整数.
//  - 字 is its own type: assignment / comparison / IO only, no
//    arithmetic and no mixing with numbers.
//  - 字符串 has no "+" concatenation yet; only == / != (and 无).
//  - Conditions of 如果 / 当 / 循环 must be 是非.
//  - 无 is assignable only to 字符串 and comparable with 字符串 / 无.
//  - Functions may be referenced before they appear (two-pass).
//  - 主函数 must exist, return 整数, and take no parameters.
//  - A non-空 function must return a value on every path.
//
// Not yet enforced: use-before-assignment of locals (needs real
// dataflow analysis) — see README / follow-up.
// ===============================================================

using T = TokenType;

namespace {

std::string u8(const std::u32string& s) { return u32_to_utf8(s); }

// Ty now lives in type.h (shared with the AST and codegen).

Ty fromTypeToken(T t) {
    switch (t) {
        case T::KW_INT:    return Ty::Int;
        case T::KW_DOUBLE: return Ty::Double;
        case T::KW_CHAR:   return Ty::Char;
        case T::KW_STRING: return Ty::String;
        case T::KW_BOOL:   return Ty::Bool;
        case T::KW_VOID:   return Ty::Void;
        default:           return Ty::Error;
    }
}

std::string tyName(Ty t) {
    switch (t) {
        case Ty::Int:    return "整数";
        case Ty::Double: return "小数";
        case Ty::Char:   return "字";
        case Ty::String: return "字符串";
        case Ty::Bool:   return "是非";
        case Ty::Void:   return "空";
        case Ty::Null:   return "无";
        case Ty::Error:  return "?";
    }
    return "?";
}

bool isNumeric(Ty t) { return t == Ty::Int || t == Ty::Double; }

std::string opSym(T op) {
    switch (op) {
        case T::PLUS:  return "+";
        case T::MINUS: return "-";
        case T::STAR:  return "*";
        case T::SLASH: return "/";
        default:       return opSymbol(op);  // reuse ast.cpp's table
    }
}

struct VarSym {
    Ty type = Ty::Error;
    int line = 0, column = 0;
};

struct FuncSym {
    Ty ret = Ty::Void;
    std::vector<Ty> params;
    int line = 0, column = 0;
};

class Analyzer {
public:
    std::vector<SemanticError> run(const Program& prog) {
        collectFunctions(prog);
        checkMain();
        for (const auto& f : prog.functions) checkFunction(f);
        return std::move(errors);
    }

private:
    std::vector<SemanticError> errors;
    std::vector<std::unordered_map<std::u32string, VarSym>> scopes;
    std::unordered_map<std::u32string, FuncSym> funcs;
    Ty currentReturn = Ty::Void;

    void err(const std::string& m, int line, int col) {
        errors.push_back({m, line, col});
    }

    // ---- scopes ----
    void pushScope() { scopes.emplace_back(); }
    void popScope()  { scopes.pop_back(); }

    void declare(const std::u32string& name, Ty type, int line, int col) {
        auto& top = scopes.back();
        if (top.count(name)) {
            err("'" + u8(name) + "' is already declared in this scope", line, col);
            return;
        }
        top[name] = VarSym{type, line, col};
    }

    const VarSym* lookup(const std::u32string& name) const {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return &found->second;
        }
        return nullptr;
    }

    // ---- type relations ----
    bool assignable(Ty target, Ty source) const {
        if (target == Ty::Error || source == Ty::Error) return true;  // suppress cascades
        if (target == source) return true;
        if (target == Ty::Double && source == Ty::Int) return true;   // widen
        if (target == Ty::String && source == Ty::Null) return true;  // 无 for strings
        return false;
    }

    // ---- function collection ----
    void collectFunctions(const Program& prog) {
        for (const auto& f : prog.functions) {
            if (funcs.count(f.name)) {
                err("function '" + u8(f.name) + "' is already defined", f.line, f.column);
                continue;
            }
            FuncSym fs;
            fs.ret = fromTypeToken(f.returnType);
            fs.line = f.line;
            fs.column = f.column;
            for (const auto& p : f.params) fs.params.push_back(fromTypeToken(p.type));
            funcs[f.name] = std::move(fs);
        }
    }

    void checkMain() {
        auto it = funcs.find(U"主函数");
        if (it == funcs.end()) {
            err("program has no 主函数 entry function", 0, 0);
            return;
        }
        const FuncSym& m = it->second;
        if (m.ret != Ty::Int) {
            err("主函数 must return 整数", m.line, m.column);
        }
        if (!m.params.empty()) {
            err("主函数 must not take parameters", m.line, m.column);
        }
    }

    // ---- functions / blocks / statements ----
    void checkFunction(const Function& f) {
        currentReturn = fromTypeToken(f.returnType);
        pushScope();
        for (const auto& p : f.params) {
            Ty pt = fromTypeToken(p.type);
            declare(p.name, pt, f.line, f.column);
        }
        if (f.body) checkBlock(*f.body, /*newScope=*/false);
        popScope();

        if (currentReturn != Ty::Void && f.body && !blockReturns(*f.body)) {
            err("function '" + u8(f.name) + "' may reach its end without returning a value of type "
                + tyName(currentReturn), f.line, f.column);
        }
    }

    void checkBlock(const Block& b, bool newScope = true) {
        if (newScope) pushScope();
        for (const auto& s : b.stmts) checkStmt(*s);
        if (newScope) popScope();
    }

    void checkStmt(const Stmt& s) {
        if (auto* v = dynamic_cast<const VarDecl*>(&s))    { checkVarDecl(*v); return; }
        if (auto* a = dynamic_cast<const AssignStmt*>(&s)) { checkAssign(*a); return; }
        if (auto* i = dynamic_cast<const IncDecStmt*>(&s)) { checkIncDec(*i); return; }
        if (auto* c = dynamic_cast<const CallStmt*>(&s))   { checkExpr(*c->call); return; }
        if (auto* f = dynamic_cast<const IfStmt*>(&s))     { checkIf(*f); return; }
        if (auto* w = dynamic_cast<const WhileStmt*>(&s))  { checkWhile(*w); return; }
        if (auto* f = dynamic_cast<const ForStmt*>(&s))    { checkFor(*f); return; }
        if (auto* r = dynamic_cast<const ReturnStmt*>(&s)) { checkReturn(*r); return; }
        if (auto* o = dynamic_cast<const OutputStmt*>(&s)) { checkOutput(*o); return; }
        if (auto* n = dynamic_cast<const InputStmt*>(&s))  { checkInput(*n); return; }
        if (auto* b = dynamic_cast<const Block*>(&s))      { checkBlock(*b, true); return; }
    }

    void checkVarDecl(const VarDecl& v) {
        Ty dt = fromTypeToken(v.type);
        if (dt == Ty::Void) {
            err("cannot declare a variable of type 空", v.line, v.column);
            dt = Ty::Error;
        }
        if (v.init) {
            Ty it = checkExpr(*v.init);
            if (!assignable(dt, it)) {
                err("cannot initialize a " + tyName(dt) + " variable with a " + tyName(it) + " value",
                    v.line, v.column);
            }
        }
        declare(v.name, dt, v.line, v.column);
    }

    void checkAssign(const AssignStmt& a) {
        const VarSym* var = lookup(a.name);
        Ty vt = Ty::Error;
        if (!var) err("'" + u8(a.name) + "' is not declared", a.line, a.column);
        else vt = var->type;
        Ty rt = checkExpr(*a.value);
        if (var && !assignable(vt, rt)) {
            err("cannot assign a " + tyName(rt) + " value to '" + u8(a.name) + "' (" + tyName(vt) + ")",
                a.line, a.column);
        }
    }

    void checkIncDec(const IncDecStmt& i) {
        const VarSym* var = lookup(i.name);
        if (!var) { err("'" + u8(i.name) + "' is not declared", i.line, i.column); return; }
        if (var->type == Ty::Error) return;   // the bad type was already reported
        if (!isNumeric(var->type)) {
            err("'" + opSymbol(i.op) + "' requires a 整数 or 小数 variable, but '" + u8(i.name)
                + "' is " + tyName(var->type), i.line, i.column);
        }
    }

    void requireBoolCond(const Expr& cond) {
        Ty ct = checkExpr(cond);
        if (ct != Ty::Error && ct != Ty::Bool) {
            err("condition must be of type 是非, found " + tyName(ct), cond.line, cond.column);
        }
    }

    void checkIf(const IfStmt& f) {
        for (const auto& br : f.branches) {
            requireBoolCond(*br.cond);
            if (br.block) checkBlock(*br.block, true);
        }
        if (f.elseBlock) checkBlock(*f.elseBlock, true);
    }

    void checkWhile(const WhileStmt& w) {
        requireBoolCond(*w.cond);
        if (w.body) checkBlock(*w.body, true);
    }

    void checkFor(const ForStmt& f) {
        pushScope();   // the loop header's variable lives for the whole loop
        if (f.init) checkStmt(*f.init);
        if (f.cond) requireBoolCond(*f.cond);
        if (f.step) checkStmt(*f.step);
        if (f.body) checkBlock(*f.body, true);
        popScope();
    }

    void checkReturn(const ReturnStmt& r) {
        if (currentReturn == Ty::Void) {
            if (r.value) err("a 空 function cannot return a value", r.line, r.column);
            return;
        }
        if (!r.value) {
            err("this function must return a value of type " + tyName(currentReturn), r.line, r.column);
            return;
        }
        Ty rt = checkExpr(*r.value);
        if (!assignable(currentReturn, rt)) {
            err("cannot return a " + tyName(rt) + " value from a function returning " + tyName(currentReturn),
                r.line, r.column);
        }
    }

    void checkOutput(const OutputStmt& o) {
        Ty t = checkExpr(*o.value);
        if (t == Ty::Void) err("cannot 输出 a 空 value", o.line, o.column);
    }

    void checkInput(const InputStmt& n) {
        const VarSym* var = lookup(n.name);
        if (!var) { err("'" + u8(n.name) + "' is not declared", n.line, n.column); return; }
        if (var->type == Ty::Error) return;   // the bad type was already reported
        // 输入 is type-directed: 整数 reads an i64, 小数 a double, 字 one
        // codepoint. 
        // TODO: 字符串 (needs a buffer) and 是非 (needs an input
        // convention) are not defined yet.
        if (var->type != Ty::Int && var->type != Ty::Double && var->type != Ty::Char) {
            err("输入 cannot yet read into a " + tyName(var->type) + " variable", n.line, n.column);
        }
    }

    // ---- expression typing ----
    // Type every expression and record the result on the node, so codegen
    // can read it back instead of re-running the type rules.
    Ty checkExpr(const Expr& e) {
        Ty t = checkExprImpl(e);
        e.ty = t;
        return t;
    }

    Ty checkExprImpl(const Expr& e) {
        if (dynamic_cast<const IntLiteral*>(&e))    return Ty::Int;
        if (dynamic_cast<const DoubleLiteral*>(&e)) return Ty::Double;
        if (dynamic_cast<const StringLiteral*>(&e)) return Ty::String;
        if (dynamic_cast<const CharLiteral*>(&e))   return Ty::Char;
        if (dynamic_cast<const BoolLiteral*>(&e))   return Ty::Bool;
        if (dynamic_cast<const NullLiteral*>(&e))   return Ty::Null;
        if (auto* v = dynamic_cast<const VarRef*>(&e))    return checkVarRef(*v);
        if (auto* u = dynamic_cast<const UnaryExpr*>(&e)) return checkUnary(*u);
        if (auto* b = dynamic_cast<const BinaryExpr*>(&e))return checkBinary(*b);
        if (auto* c = dynamic_cast<const CallExpr*>(&e))  return checkCall(*c);
        return Ty::Error;
    }

    Ty checkVarRef(const VarRef& v) {
        const VarSym* var = lookup(v.name);
        if (!var) { err("'" + u8(v.name) + "' is not declared", v.line, v.column); return Ty::Error; }
        return var->type;
    }

    Ty checkUnary(const UnaryExpr& u) {
        Ty o = checkExpr(*u.operand);
        if (o == Ty::Error) return Ty::Error;
        if (!isNumeric(o)) {
            err("unary '-' requires a 整数 or 小数 operand, found " + tyName(o), u.line, u.column);
            return Ty::Error;
        }
        return o;
    }

    Ty checkBinary(const BinaryExpr& b) {
        Ty l = checkExpr(*b.left);
        Ty r = checkExpr(*b.right);
        if (l == Ty::Error || r == Ty::Error) return Ty::Error;

        switch (b.op) {
            case T::PLUS: case T::MINUS: case T::STAR: case T::SLASH:
                if (isNumeric(l) && isNumeric(r)) {
                    // Integer division by a literal 0 traps at runtime; the
                    // 小数 case is left alone (it yields IEEE inf, not a crash).
                    if (b.op == T::SLASH && l == Ty::Int && r == Ty::Int && isIntZero(*b.right))
                        err("division by zero", b.right->line, b.right->column);
                    return (l == Ty::Double || r == Ty::Double) ? Ty::Double : Ty::Int;
                }
                err("operator '" + opSym(b.op) + "' requires 整数 or 小数 operands, found "
                    + tyName(l) + " and " + tyName(r), b.line, b.column);
                return Ty::Error;

            case T::LESS: case T::LESS_EQUAL: case T::GREATER: case T::GREATER_EQUAL:
                if ((isNumeric(l) && isNumeric(r)) || (l == Ty::Char && r == Ty::Char))
                    return Ty::Bool;
                err("operator '" + opSymbol(b.op) + "' cannot compare " + tyName(l) + " and " + tyName(r),
                    b.line, b.column);
                return Ty::Error;

            case T::EQUAL_EQUAL: case T::NOT_EQUAL:
                if (comparableEq(l, r)) return Ty::Bool;
                err("operator '" + opSymbol(b.op) + "' cannot compare " + tyName(l) + " and " + tyName(r),
                    b.line, b.column);
                return Ty::Error;

            default:
                return Ty::Error;
        }
    }

    // An integer literal whose value is 0, for catching `x / 0` at compile time.
    static bool isIntZero(const Expr& e) {
        auto* lit = dynamic_cast<const IntLiteral*>(&e);
        return lit && lit->value == 0;
    }

    // Equality is allowed for: two numerics (with widening), two values of the
    // same type, or any 字符串 / 无 mix.
    bool comparableEq(Ty l, Ty r) const {
        if (isNumeric(l) && isNumeric(r)) return true;
        if (l == r && l != Ty::Void) return true;
        bool lStrNull = (l == Ty::String || l == Ty::Null);
        bool rStrNull = (r == Ty::String || r == Ty::Null);
        if (lStrNull && rStrNull) return true;
        return false;
    }

    Ty checkCall(const CallExpr& c) {
        auto it = funcs.find(c.callee);
        if (it == funcs.end()) {
            err("function '" + u8(c.callee) + "' is not declared", c.line, c.column);
            for (const auto& a : c.args) checkExpr(*a);   // still surface argument errors
            return Ty::Error;
        }
        const FuncSym& fs = it->second;
        if (c.args.size() != fs.params.size()) {
            err("function '" + u8(c.callee) + "' expects " + std::to_string(fs.params.size())
                + " argument(s) but got " + std::to_string(c.args.size()), c.line, c.column);
        }
        size_t n = c.args.size() < fs.params.size() ? c.args.size() : fs.params.size();
        for (size_t i = 0; i < c.args.size(); i++) {
            Ty at = checkExpr(*c.args[i]);
            if (i < n && !assignable(fs.params[i], at)) {
                err("argument " + std::to_string(i + 1) + " of '" + u8(c.callee) + "': cannot pass a "
                    + tyName(at) + " value where " + tyName(fs.params[i]) + " is expected",
                    c.args[i]->line, c.args[i]->column);
            }
        }
        return fs.ret;
    }

    // ---- "returns on every path" analysis ----
    bool blockReturns(const Block& b) const {
        for (const auto& s : b.stmts) if (alwaysReturns(*s)) return true;
        return false;
    }

    bool alwaysReturns(const Stmt& s) const {
        if (dynamic_cast<const ReturnStmt*>(&s)) return true;
        if (auto* b = dynamic_cast<const Block*>(&s)) return blockReturns(*b);
        if (auto* f = dynamic_cast<const IfStmt*>(&s)) {
            if (!f->elseBlock) return false;
            for (const auto& br : f->branches)
                if (!br.block || !blockReturns(*br.block)) return false;
            return blockReturns(*f->elseBlock);
        }
        if (auto* w = dynamic_cast<const WhileStmt*>(&s)) return isAlwaysTrue(w->cond.get());
        if (auto* fo = dynamic_cast<const ForStmt*>(&s)) return fo->cond == nullptr || isAlwaysTrue(fo->cond.get());
        return false;
    }

    // There is no 跳出/break, so a loop whose condition is literally 真 (or a
    // 循环 with no condition) never falls through — treat it as "returns".
    static bool isAlwaysTrue(const Expr* cond) {
        auto* b = dynamic_cast<const BoolLiteral*>(cond);
        return b && b->value;
    }
};

} // namespace

std::vector<SemanticError> analyze(const Program& program) {
    return Analyzer{}.run(program);
}
