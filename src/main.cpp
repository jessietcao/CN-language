#include "lexer.h"
#include "parser.h"
#include "sema.h"
#include "token.h"
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>

int main(int argc, char** argv) {
    bool printTokens = false;
    const char* path = nullptr;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--tokens") == 0) printTokens = true;
        else path = argv[i];
    }
    if (!path) {
        std::cerr << "Usage: " << argv[0] << " [--tokens] <source-file>\n";
        return 1;
    }

    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "Could not open file: " << path << "\n";
        return 1;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();

    std::u32string source;
    try {
        source = utf8_to_u32(buffer.str());
    } catch (const std::exception& e) {
        std::cerr << path << ": " << e.what() << "\n";
        return 1;
    }

    std::vector<Token> tokens = Lexer(source).tokenize();

    if (printTokens) {
        for (const Token& tok : tokens) {
            std::cout << "[" << tok.line << ":" << tok.column << "] "
                      << tokenTypeName(tok.type)
                      << " \"" << u32_to_utf8(tok.text) << "\"\n";
        }
        return 0;
    }

    std::unique_ptr<Program> program;
    try {
        Parser parser(std::move(tokens));
        program = parser.parseProgram();
    } catch (const ParseError& e) {
        std::cerr << path << ":" << e.line << ":" << e.column << ": error: " << e.what() << "\n";
        return 1;
    }

    std::vector<SemanticError> errors = analyze(*program);
    if (!errors.empty()) {
        for (const SemanticError& e : errors) {
            std::cerr << path << ":" << e.line << ":" << e.column << ": error: " << e.message << "\n";
        }
        return 1;
    }

    program->print();
    return 0;
}