#pragma once
#include "ast.h"
#include <string>
#include <vector>

// ---------------------------------------------------------------
// Semantic analysis: the pass that runs after parsing.
//
// It checks everything the grammar cannot: that names are declared
// before use, that types line up across operators / assignments /
// calls / returns, that conditions are 是非 (bool), and that a
// non-空 function returns a value on every path.
//
// The parser guarantees the tree is well-formed; this pass decides
// whether it is well-typed. It never throws — instead it collects
// every problem it finds so one run reports them all.
// ---------------------------------------------------------------

struct SemanticError {
    std::string message;
    int line = 0;
    int column = 0;
};

// Analyze a parsed program. An empty result means it is well-typed.
std::vector<SemanticError> analyze(const Program& program);
