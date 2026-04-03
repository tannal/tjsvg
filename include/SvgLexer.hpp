#pragma once

#include <string>
#include <vector>

namespace tjsvg {


enum class TokenType {
    TagStart,    // <rect, <circle
    TagEnd,      // >
    Attribute,   // x, y, width, fill
    Value,       // "10", "red", "#FF0000"
    Slash,       // / (用于自闭合标签 />)
    EndOfFile
};

struct Token {
    TokenType type;
    std::string text;
};

class SvgLexer {
public:
    explicit SvgLexer(const std::string& source);
    
    // 获取下一个 Token
    Token nextToken();
    
    // 一次性获取所有 Token（方便调试）
    std::vector<Token> tokenize();

private:
    std::string m_source;
    size_t m_cursor = 0;

    void skipWhitespace();
    char peek() const;
    char consume();
    std::string consumeWhile(bool (*condition)(char));
};

}