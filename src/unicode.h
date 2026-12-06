#pragma once
#include <string>

// ---------- UTF-8 <-> UTF-32 ----------
// Minimal, dependency-free conversion. std::codecvt is deprecated and we don't
// need anything fancier than this for reading source files and printing them.
//
// Kept in its own module (not in the lexer) so the parser, AST and later passes
// can format text for output without depending on the lexer.

// Decode a UTF-8 encoded std::string into a std::u32string of codepoints.
std::u32string utf8_to_u32(const std::string& input);

// Encode a std::u32string back into UTF-8, for printing to the terminal.
std::string u32_to_utf8(const std::u32string& input);
