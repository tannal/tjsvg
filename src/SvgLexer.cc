#include "SvgLexer.hpp"
#include <cctype>

using namespace tjsvg;

SvgLexer::SvgLexer(const std::string& source) : m_source(source) {}

void SvgLexer::skipWhitespace() {
    while (m_cursor < m_source.length() && std::isspace(m_source[m_cursor])) {
        m_cursor++;
    }
}

char SvgLexer::peek() const {
    if (m_cursor >= m_source.length()) return '\0';
    return m_source[m_cursor];
}

char SvgLexer::consume() {
    return m_source[m_cursor++];
}

Token SvgLexer::nextToken() {
    skipWhitespace();

    if (m_cursor >= m_source.length()) {
        return { TokenType::EndOfFile, "" };
    }

    char c = peek();

    // 1. 处理标签开始
    if (c == '<') {
        consume();
        if (peek() == '/') { // 处理结束标签 </svg>
            consume();
            std::string name = "";
            while (m_cursor < m_source.length() && std::isalnum(peek())) {
                name += consume();
            }
            return { TokenType::TagEnd, name };
        }
        
        // 处理起始标签 <rect
        std::string name = "";
        while (m_cursor < m_source.length() && std::isalnum(peek())) {
            name += consume();
        }
        return { TokenType::TagStart, name };
    }

    // 2. 处理标签结束或自闭合
    if (c == '>') {
        consume();
        return { TokenType::TagEnd, ">" };
    }
    if (c == '/') {
        consume();
        return { TokenType::Slash, "/" };
    }

    // 3. 处理属性值 (引号内的内容)
    if (c == '\"') {
        consume(); // 跳过左引号
        std::string val = "";
        while (m_cursor < m_source.length() && peek() != '\"') {
            val += consume();
        }
        consume(); // 跳过右引号
        return { TokenType::Value, val };
    }

    // 4. 处理属性名 (如 x, fill) 或等号
    if (std::isalnum(c) || c == '-') {
        std::string name = "";
        while (m_cursor < m_source.length() && (std::isalnum(peek()) || peek() == '-')) {
            name += consume();
        }
        // 如果后面跟着 '='，它就是一个属性名
        skipWhitespace();
        if (peek() == '=') {
            consume(); // 跳过 '='
            return { TokenType::Attribute, name };
        }
        return { TokenType::Value, name }; // 兜底处理
    }

    // 无法识别的字符跳过
    consume();
    return nextToken();
}

std::vector<Token> SvgLexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token t = nextToken();
        if (t.type == TokenType::EndOfFile) break;
        tokens.push_back(t);
    }
    return tokens;
}