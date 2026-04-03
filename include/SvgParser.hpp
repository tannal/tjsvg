#pragma once

#include "SvgLexer.hpp"
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>

namespace tjsvg {

/**
 * 路径指令类型
 */
enum class PathCommandType {
    MoveTo,      // M, m
    LineTo,      // L, l
    CurveTo,     // C, c (Cubic Bezier)
    QuadTo,      // Q, q (Quadratic Bezier)
    ClosePath,   // Z, z
    HLineTo,     // H, h (Horizontal)
    VLineTo,     // V, v (Vertical)
    SmoothCurveTo, // S, s
    SmoothQuadTo   // T, t
};

/**
 * 单条路径指令及其参数
 */
struct PathCommand {
    PathCommandType type;
    bool relative;           // 是否为相对坐标 (小写指令)
    std::vector<float> args; // 指令参数
};

/**
 * SVG 元素节点
 */
struct SvgElement {
    std::string tagName;
    std::map<std::string, std::string> attributes;
    std::vector<std::shared_ptr<SvgElement>> children;
    
    // 弱引用父节点，用于样式继承 (fill, stroke 等)
    std::weak_ptr<SvgElement> parent;

    // 辅助方法：向上查找属性
    std::string getAttribute(const std::string& name) const {
        auto it = attributes.find(name);
        if (it != attributes.end()) return it->second;
        if (auto p = parent.lock()) return p->getAttribute(name);
        return "";
    }
};

/**
 * PathParser: 专门负责解析 path 标签中 "d" 属性的微语法
 * 这是一个工业级的状态机实现
 */
class PathParser {
public:
    static std::vector<PathCommand> parse(const std::string& d);

private:
    struct Cursor {
        const std::string& data;
        size_t pos = 0;
        bool isEnd() const { return pos >= data.length(); }
        char peek() const { return isEnd() ? '\0' : data[pos]; }
        void advance() { if (!isEnd()) pos++; }
    };

    static void skipWhitespace(Cursor& c);
    static float parseNumber(Cursor& c);
    static bool isDigit(char ch);
    static bool isCommand(char ch);
};

/**
 * SvgParser: 负责 XML 结构的解析
 */
class SvgParser {
public:
    explicit SvgParser(std::vector<Token> tokens);
    
    // 解析入口：返回根节点（通常是 <svg>）
    std::shared_ptr<SvgElement> parse();

private:
    std::vector<Token> m_tokens;
    size_t m_pos = 0;

    // 核心递归下降函数
    std::shared_ptr<SvgElement> parseElement(std::shared_ptr<SvgElement> parent = nullptr);
    void parseAttributes(std::shared_ptr<SvgElement> element);

    // 辅助工具
    const Token& peek() const;
    Token consume();
    bool match(TokenType type);
    void expect(TokenType type, const std::string& errorMsg);
    bool isAtEnd() const;
};

} // namespace tjsvg