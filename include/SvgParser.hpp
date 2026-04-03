#pragma once

#include "SvgLexer.hpp"
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <optional>


namespace tjsvg {

struct SvgElement {
    std::string tagName;
    std::map<std::string, std::string> attributes;
    std::vector<std::shared_ptr<SvgElement>> children;
};

class SvgParser {
public:
    explicit SvgParser(std::vector<Token> tokens);
    
    // 解析入口：返回根节点（通常是 <svg>）
    std::shared_ptr<SvgElement> parse();

private:
    std::vector<Token> m_tokens;
    size_t m_pos = 0;

    // 核心递归下降函数
    std::shared_ptr<SvgElement> parseElement();
    void parseAttributes(std::shared_ptr<SvgElement> element);

    // 辅助工具
    const Token& peek() const;
    Token consume();
    bool match(TokenType type);
    void expect(TokenType type, const std::string& errorMsg);
    bool isAtEnd() const;
};

}
