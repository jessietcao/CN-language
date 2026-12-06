#include "unicode.h"
#include <stdexcept>

std::u32string utf8_to_u32(const std::string& input) {
    std::u32string out;
    size_t i = 0;
    while (i < input.size()) {
        unsigned char c = input[i];
        char32_t codepoint = 0;
        int extraBytes = 0;

        if ((c & 0x80) == 0x00) {           // 0xxxxxxx — 1 byte
            codepoint = c;
            extraBytes = 0;
        } else if ((c & 0xE0) == 0xC0) {    // 110xxxxx — 2 bytes
            codepoint = c & 0x1F;
            extraBytes = 1;
        } else if ((c & 0xF0) == 0xE0) {    // 1110xxxx — 3 bytes (most CJK chars land here)
            codepoint = c & 0x0F;
            extraBytes = 2;
        } else if ((c & 0xF8) == 0xF0) {    // 11110xxx — 4 bytes
            codepoint = c & 0x07;
            extraBytes = 3;
        } else {
            throw std::runtime_error("Invalid UTF-8 byte in source file");
        }

        if (extraBytes > 0 && i + extraBytes >= input.size()) {
            throw std::runtime_error("Truncated UTF-8 sequence in source file");
        }

        for (int b = 1; b <= extraBytes; b++) { // continuation bytes: 10xxxxxx
            unsigned char cont = input[i + b];
            if ((cont & 0xC0) != 0x80) {
                throw std::runtime_error("Malformed UTF-8 continuation byte");
            }
            codepoint = (codepoint << 6) | (cont & 0x3F);
        }

        out.push_back(codepoint);
        i += extraBytes + 1;
    }
    return out;
}

std::string u32_to_utf8(const std::u32string& input) {
    std::string out;
    for (char32_t cp : input) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}
