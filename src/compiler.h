#pragma once
#include "token.h"
#include <string>
#include <vector>

// ---------------------------------------------------------------
// The compiler driver: the whole pipeline behind one call.
//
// main() used to wire the lexer, parser and semantic pass together
// itself and write straight to std::cout / std::cerr. That made the
// pipeline impossible to reuse. This module runs the same stages but
// returns the result as data, so any frontend can decide how to show
// it:
//   - the CLI (main.cpp) formats it as text
//   - a future WebAssembly build can serialize it to JSON for a
//     browser playground
//
// compile() never writes to a stream and never throws. A syntax error
// becomes a Diagnostic in the result, just like a semantic error.
// ---------------------------------------------------------------

// One problem found while compiling, with its 1-based source location.
// Parser errors (one, fatal) and semantic errors (many, collected) are
// normalized into this single shape so every frontend renders them alike.
struct Diagnostic {
    std::string message;
    int line = 0;
    int column = 0;
};

// Everything the pipeline produces for one source input.
struct CompileResult {
    bool ok = false;                 // true only when errors is empty
    std::vector<Token> tokens;       // from the lexer; always populated
    std::string ast;                 // AST tree dump; empty if parsing failed
    std::vector<Diagnostic> errors;  // parse or semantic errors; empty on success
};

// Run lex -> parse -> analyze on already-decoded (UTF-32) source.
CompileResult compile(const std::u32string& source);

// Convenience for callers holding UTF-8 bytes (e.g. a JS string crossing
// the WASM boundary). Decodes first; a malformed-UTF-8 input is reported
// as a single Diagnostic at 0:0 rather than throwing.
CompileResult compile(const std::string& utf8Source);
