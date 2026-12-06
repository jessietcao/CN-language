#include "compiler.h"
#include "ast.h"
#include "lexer.h"
#include "parser.h"
#include "sema.h"
#include "unicode.h"
#include <exception>
#include <memory>
#include <sstream>

CompileResult compile(const std::u32string& source) {
    CompileResult result;

    // 1. Lex the whole input in one pass. These tokens are always handed
    //    back, even if later stages fail, so a frontend can show them.
    result.tokens = Lexer(source).tokenize();

    // 2. Parse. v1 stops at the first syntax error, thrown as a ParseError.
    //    The parser takes the token vector by value, so copy it: the caller
    //    still gets result.tokens.
    std::unique_ptr<Program> program;
    try {
        Parser parser(result.tokens);
        program = parser.parseProgram();
    } catch (const ParseError& e) {
        result.errors.push_back({e.what(), e.line, e.column});
        return result;                 // ok stays false; no AST to show
    }

    // The tree is well-formed now, so render it regardless of what the
    // semantic pass finds below. A playground can show the AST even when
    // the program is not yet well-typed.
    std::ostringstream ast;
    program->print(ast);
    result.ast = ast.str();

    // 3. Analyze. Collects every type / scope / return problem in one run.
    for (const SemanticError& e : analyze(*program)) {
        result.errors.push_back({e.message, e.line, e.column});
    }

    result.ok = result.errors.empty();
    return result;
}

CompileResult compile(const std::string& utf8Source) {
    try {
        return compile(utf8_to_u32(utf8Source));
    } catch (const std::exception& e) {
        CompileResult result;
        result.errors.push_back({e.what(), 0, 0});
        return result;
    }
}
