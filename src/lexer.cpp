#include "lexer.h"
#include <cstdint>
#include <stdexcept>

// ---------- Keyword table ----------
// U-prefixed literals (U"...") are UTF-32 string literals — the compiler
// encodes the Chinese characters directly as char32_t codepoints for us.

const std::unordered_map<std::u32string, TokenType> Lexer::keywords = {
    {U"整数", TokenType::KW_INT},
    {U"小数", TokenType::KW_DOUBLE},
    {U"字",   TokenType::KW_CHAR},
    {U"字符串", TokenType::KW_STRING},
    {U"是非", TokenType::KW_BOOL},
    {U"空",   TokenType::KW_VOID},
    {U"真",   TokenType::KW_TRUE},
    {U"假",   TokenType::KW_FALSE},
    {U"无",   TokenType::KW_NULL},
    {U"如果", TokenType::KW_IF},
    {U"否则", TokenType::KW_ELIF},
    {U"其他", TokenType::KW_ELSE},
    {U"当",   TokenType::KW_WHILE},
    {U"循环", TokenType::KW_FOR},
    {U"返回", TokenType::KW_RETURN},
    {U"主函数", TokenType::KW_MAIN},
    {U"输入", TokenType::KW_INPUT},
    {U"输出", TokenType::KW_OUTPUT},
};

// ---------- Lexer ----------

Lexer::Lexer(std::u32string source) : src(std::move(source)) {}

char32_t Lexer::peek(int offset) const {
    size_t p = pos + offset;
    if (p >= src.size()) return U'\0';
    return src[p];
}

char32_t Lexer::advance() {
    char32_t c = src[pos++];
    if (c == U'\n') { line++; col = 1; }
    else { col++; }
    return c;
}

bool Lexer::isAtEnd() const {
    return pos >= src.size();
}

bool Lexer::isDigit(char32_t c) const {
    return c >= U'0' && c <= U'9';
}

bool Lexer::isWordChar(char32_t c) const {
    // ASCII letters/digits/underscore, or CJK Unified Ideographs (main block).
    // Extend this range later if you want CJK Extension A/B or other blocks.
    bool ascii = (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') ||
                 (c >= U'0' && c <= U'9') || c == U'_';
    bool cjk = (c >= 0x4E00 && c <= 0x9FFF);
    return ascii || cjk;
}

void Lexer::skipWhitespaceAndComments() {
    while (!isAtEnd()) {
        char32_t c = peek();
        if (c == U' ' || c == U'\t' || c == U'\r' || c == U'\n') {
            advance();
        } else if (c == U'/' && peek(1) == U'/') {
            // line comment, e.g. //注释
            while (!isAtEnd() && peek() != U'\n') advance();
        } else {
            break;
        }
    }
}

Token Lexer::makeToken(TokenType type, const std::u32string& text, int startLine, int startCol) {
    return Token{type, text, startLine, startCol};
}

Token Lexer::lexIdentifierOrKeyword() {
    int startLine = line, startCol = col;
    size_t start = pos;
    while (!isAtEnd() && isWordChar(peek())) advance();
    std::u32string text = src.substr(start, pos - start);

    auto it = keywords.find(text);
    TokenType type = (it != keywords.end()) ? it->second : TokenType::IDENTIFIER;
    return makeToken(type, text, startLine, startCol);
}

Token Lexer::lexNumber() {
    int startLine = line, startCol = col;
    size_t start = pos;
    bool isDouble = false;
    while (!isAtEnd() && isDigit(peek())) advance();
    if (peek() == U'.' && isDigit(peek(1))) {
        isDouble = true;
        advance(); // consume '.'
        while (!isAtEnd() && isDigit(peek())) advance();
    }
    std::u32string text = src.substr(start, pos - start);
    return makeToken(isDouble ? TokenType::DOUBLE_LITERAL : TokenType::INT_LITERAL,
                      text, startLine, startCol);
}

Token Lexer::lexString() {
    int startLine = line, startCol = col;
    advance(); // consume opening " or “
    size_t start = pos;
    // Close on either the fullwidth ” or the ASCII ", mirroring the openers.
    while (!isAtEnd() && peek() != U'”' && peek() != U'"') advance();
    std::u32string text = src.substr(start, pos - start);
    if (!isAtEnd()) advance(); // consume closing quote
    return makeToken(TokenType::STRING_LITERAL, text, startLine, startCol);
}

Token Lexer::lexChar() {
    int startLine = line, startCol = col;
    advance(); // consume opening ' or ‘
    size_t start = pos;
    // Close on either the fullwidth ’ or the ASCII ', mirroring the openers.
    while (!isAtEnd() && peek() != U'’' && peek() != U'\'') advance();
    std::u32string text = src.substr(start, pos - start);
    if (!isAtEnd()) advance(); // consume closing quote
    return makeToken(TokenType::CHAR_LITERAL, text, startLine, startCol);
}

Token Lexer::lexSymbol() {
    int startLine = line, startCol = col;
    char32_t c = advance();

    switch (c) {
        case U'(':
        case 0xFF08: // （
            return makeToken(TokenType::LPAREN, U"(", startLine, startCol);
        case U')':
        case 0xFF09: // ）
            return makeToken(TokenType::RPAREN, U")", startLine, startCol);
        case U'{':
        case 0xFF5B: // ｛ (fullwidth left curly bracket)
            return makeToken(TokenType::LBRACE, U"{", startLine, startCol);
        case U'}':
        case 0xFF5D: // ｝ (fullwidth right curly bracket)
            return makeToken(TokenType::RBRACE, U"}", startLine, startCol);
        case U',':
        case 0xFF0C: // ，(fullwidth comma)
            return makeToken(TokenType::COMMA, U",", startLine, startCol);
        case 0x3002: // 。(ideographic full stop) — statement terminator
            return makeToken(TokenType::PERIOD, U"。", startLine, startCol);
        case U';':
        case 0xFF1B: // ；(fullwidth semicolon)
            return makeToken(TokenType::SEMICOLON, U";", startLine, startCol);
        case U'=':
            if (peek() == U'=') { advance(); return makeToken(TokenType::EQUAL_EQUAL, U"==", startLine, startCol); }
            return makeToken(TokenType::ASSIGN, U"=", startLine, startCol);
        case U'+':
            if (peek() == U'+') { advance(); return makeToken(TokenType::PLUS_PLUS, U"++", startLine, startCol); }
            return makeToken(TokenType::PLUS, U"+", startLine, startCol);
        case U'-':
            if (peek() == U'-') { advance(); return makeToken(TokenType::MINUS_MINUS, U"--", startLine, startCol); }
            return makeToken(TokenType::MINUS, U"-", startLine, startCol);
        case U'*': return makeToken(TokenType::STAR, U"*", startLine, startCol);
        case U'/': return makeToken(TokenType::SLASH, U"/", startLine, startCol);
        case U'<':
            if (peek() == U'=') { advance(); return makeToken(TokenType::LESS_EQUAL, U"<=", startLine, startCol); }
            return makeToken(TokenType::LESS, U"<", startLine, startCol);
        case U'>':
            if (peek() == U'=') { advance(); return makeToken(TokenType::GREATER_EQUAL, U">=", startLine, startCol); }
            return makeToken(TokenType::GREATER, U">", startLine, startCol);
        case U'!':
            if (peek() == U'=') { advance(); return makeToken(TokenType::NOT_EQUAL, U"!=", startLine, startCol); }
            return makeToken(TokenType::UNKNOWN, U"!", startLine, startCol);
        default: {
            std::u32string text(1, c);
            return makeToken(TokenType::UNKNOWN, text, startLine, startCol);
        }
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;

    // Skip a UTF-8 byte-order mark (U+FEFF) if the file begins with one.
    // Only at the very start: a mid-stream U+FEFF is a zero-width no-break
    // space and is left for later handling.
    if (!isAtEnd() && peek() == U'\uFEFF') advance();

    while (true) {
        skipWhitespaceAndComments();
        if (isAtEnd()) {
            tokens.push_back(makeToken(TokenType::END_OF_FILE, U"", line, col));
            break;
        }

        char32_t c = peek();
        if (isWordChar(c) && !isDigit(c)) {
            tokens.push_back(lexIdentifierOrKeyword());
        } else if (isDigit(c)) {
            tokens.push_back(lexNumber());
        } else if (c == U'“' || c == U'"') {
            tokens.push_back(lexString());
        } else if (c == U'‘' || c == U'\'') {
            tokens.push_back(lexChar());
        } else {
            tokens.push_back(lexSymbol());
        }
    }

    return tokens;
}