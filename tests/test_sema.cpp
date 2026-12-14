#include "lexer.h"
#include "parser.h"
#include "sema.h"
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;
static int total = 0;

#define CHECK(cond, name) do { \
    total++; \
    if (!(cond)) { failures++; std::cout << "FAIL: " << name << "\n"; } \
    else { std::cout << "ok:   " << name << "\n"; } \
} while (0)

// Lex + parse + analyze, returning the semantic errors.
static std::vector<SemanticError> sema(const std::string& src) {
    Parser p(Lexer(utf8_to_u32(src)).tokenize());
    auto prog = p.parseProgram();
    return analyze(*prog);
}

// A program with no semantic errors.
static bool ok(const std::string& src) { return sema(src).empty(); }

// A program that reports at least one error whose message contains `sub`.
static bool hasErr(const std::string& src, const std::string& sub) {
    for (const auto& e : sema(src))
        if (e.message.find(sub) != std::string::npos) return true;
    return false;
}

int main() {
    // ---------- well-formed programs ----------
    CHECK(ok("整数 主函数() { 返回 0。 }"), "minimal main");
    CHECK(ok("整数 主函数() { 小数 价格 = 5。 返回 0。 }"), "整数 widens to 小数");
    CHECK(ok("整数 主函数() { 字符串 名字 = 无。 返回 0。 }"), "无 assignable to 字符串");
    CHECK(ok("整数 主函数() { 如果 (真) { } 返回 0。 }"), "是非 condition");
    CHECK(ok("空 打印() { } 整数 主函数() { 打印()。 返回 0。 }"), "void call statement");
    CHECK(ok("整数 加(整数 甲, 整数 乙) { 返回 甲 + 乙。 } 整数 主函数() { 返回 加(1, 2)。 }"), "call with matching args");
    CHECK(ok("整数 主函数() { 整数 x = 平方(3)。 返回 x。 } 整数 平方(整数 n) { 返回 n * n。 }"), "forward reference to a later function");
    CHECK(ok("整数 f() { 如果 (真) { 返回 1。 } 其他 { 返回 2。 } } 整数 主函数() { 返回 0。 }"), "if/else returns on all paths");
    CHECK(ok("整数 f() { 当 (真) { 返回 1。 } } 整数 主函数() { 返回 0。 }"), "infinite loop counts as returning");
    CHECK(ok("整数 主函数() { 整数 甲 = 1。 { 小数 甲 = 2.0。 } 返回 0。 }"), "inner scope may shadow outer");

    // ---------- entry function ----------
    CHECK(hasErr("整数 其它() { 返回 0。 }", "主函数"), "missing 主函数");
    CHECK(hasErr("小数 主函数() { 返回 1.0。 }", "must return"), "主函数 must return 整数");
    CHECK(hasErr("整数 主函数(整数 甲) { 返回 0。 }", "must not take"), "主函数 must take no parameters");
    CHECK(hasErr("整数 甲() { 返回 0。 } 整数 甲() { 返回 1。 } 整数 主函数() { 返回 0。 }", "already defined"), "duplicate function");

    // ---------- names and scopes ----------
    CHECK(hasErr("整数 主函数() { 甲 = 1。 返回 0。 }", "not declared"), "assign to undeclared variable");
    CHECK(hasErr("整数 主函数() { 整数 甲。 整数 甲。 返回 0。 }", "already declared"), "duplicate declaration in a scope");
    CHECK(hasErr("整数 主函数() { 输出 (甲)。 返回 0。 }", "not declared"), "use of undeclared variable");

    // ---------- types ----------
    CHECK(hasErr("整数 主函数() { 小数 价格 = 5。 整数 甲 = 价格。 返回 0。 }", "initialize"), "小数 does not narrow to 整数");
    CHECK(hasErr("整数 主函数() { 整数 n = 无。 返回 0。 }", "无"), "无 not assignable to 整数");
    CHECK(hasErr("整数 主函数() { 整数 n = “x” + 1。 返回 0。 }", "operator '+'"), "字符串 has no arithmetic");
    CHECK(hasErr("整数 主函数() { 字 c = ‘甲’。 整数 n = c + 1。 返回 0。 }", "operator '+'"), "字 does not mix with numbers");
    CHECK(hasErr("整数 主函数() { 如果 (1) { } 返回 0。 }", "condition"), "non-是非 condition rejected");
    CHECK(hasErr("整数 主函数() { 字符串 s = “x”。 s++。 返回 0。 }", "requires"), "++ requires a numeric variable");
    CHECK(hasErr("整数 主函数() { 输出 (打印())。 返回 0。 } 空 打印() { }", "输出"), "cannot 输出 a 空 value");

    // ---------- returns ----------
    CHECK(hasErr("整数 主函数() { }", "returning"), "non-void function must return on all paths");
    CHECK(hasErr("空 打印() { 返回 5。 } 整数 主函数() { 返回 0。 }", "cannot return"), "void function cannot return a value");
    CHECK(hasErr("整数 f() { 返回 2.5。 } 整数 主函数() { 返回 0。 }", "cannot return"), "returned 小数 does not narrow to 整数");

    // ---------- calls ----------
    CHECK(hasErr("整数 主函数() { 整数 x = f()。 返回 0。 }", "not declared"), "call to undeclared function");
    CHECK(hasErr("整数 加(整数 甲, 整数 乙) { 返回 甲 + 乙。 } 整数 主函数() { 返回 加(1)。 }", "expects"), "wrong argument count");
    CHECK(hasErr("整数 加(整数 甲) { 返回 甲。 } 整数 主函数() { 返回 加(“x”)。 }", "cannot pass"), "wrong argument type");
    CHECK(hasErr("空 打印() { } 整数 主函数() { 整数 x。 x = 打印()。 返回 0。 }", "assign"), "void result cannot be assigned");

    // ---------- division by zero ----------
    CHECK(hasErr("整数 主函数() { 整数 x = 1 / 0。 返回 0。 }", "division by zero"), "integer division by a literal 0");
    CHECK(ok("整数 主函数() { 小数 x = 1.0 / 0.0。 返回 0。 }"), "小数 division by 0.0 is allowed (yields inf)");

    // ---------- 输入 by type ----------
    CHECK(ok("整数 主函数() { 整数 n。 输入 (n)。 返回 0。 }"), "输入 into 整数");
    CHECK(ok("整数 主函数() { 小数 d。 输入 (d)。 返回 0。 }"), "输入 into 小数");
    CHECK(ok("整数 主函数() { 字 c。 输入 (c)。 返回 0。 }"), "输入 into 字");
    CHECK(hasErr("整数 主函数() { 字符串 s = 无。 输入 (s)。 返回 0。 }", "cannot yet read"), "输入 into 字符串 is rejected for now");
    CHECK(hasErr("整数 主函数() { 是非 b = 真。 输入 (b)。 返回 0。 }", "cannot yet read"), "输入 into 是非 is rejected for now");

    std::cout << "\n" << (total - failures) << "/" << total << " passed\n";
    return failures ? 1 : 0;
}
