#include "SvgParser.hpp"
#include <stdexcept>
#include <iostream>
#include <cctype>
#include <algorithm>

namespace tjsvg {

// ==========================================
// SvgParser 实现 (XML 结构)
// ==========================================

SvgParser::SvgParser(std::vector<Token> tokens) : m_tokens(std::move(tokens)) {}

const Token& SvgParser::peek() const {
    return m_tokens[m_pos];
}

Token SvgParser::consume() {
    if (!isAtEnd()) return m_tokens[m_pos++];
    return { TokenType::EndOfFile, "" };
}

bool SvgParser::isAtEnd() const {
    return m_pos >= m_tokens.size() || peek().type == TokenType::EndOfFile;
}

bool SvgParser::match(TokenType type) {
    if (isAtEnd() || peek().type != type) return false;
    m_pos++;
    return true;
}

void SvgParser::expect(TokenType type, const std::string& errorMsg) {
    if (peek().type != type) {
        throw std::runtime_error("Parser Error: " + errorMsg + " at token: " + peek().text);
    }
    m_pos++;
}

std::shared_ptr<SvgElement> SvgParser::parse() {
    while (!isAtEnd() && peek().type != TokenType::TagStart) {
        consume();
    }
    return parseElement(nullptr);
}

std::shared_ptr<SvgElement> SvgParser::parseElement(std::shared_ptr<SvgElement> parent) {
    auto element = std::make_shared<SvgElement>();
    element->parent = parent; // 设置父节点以支持样式继承
    
    Token startToken = consume(); 
    if (startToken.type != TokenType::TagStart) return nullptr;
    element->tagName = startToken.text;

    parseAttributes(element);

    if (match(TokenType::Slash)) {
        expect(TokenType::TagEnd, "Expected '>' after '/'");
    } 
    else {
        expect(TokenType::TagEnd, "Expected '>'");
        while (!isAtEnd()) {
            // 检查结束标签
            if (peek().type == TokenType::TagEnd && !peek().text.empty() && peek().text != ">") {
                if (peek().text == element->tagName) {
                    consume(); 
                    break;
                }
            }
            
            if (peek().type == TokenType::TagStart) {
                auto child = parseElement(element);
                if (child) element->children.push_back(child);
            } else {
                consume(); 
            }
        }
    }
    return element;
}

void SvgParser::parseAttributes(std::shared_ptr<SvgElement> element) {
    while (!isAtEnd() && peek().type == TokenType::Attribute) {
        Token attr = consume();
        if (peek().type == TokenType::Value) {
            Token val = consume();
            element->attributes[attr.text] = val.text;
        }
    }
}

// ==========================================
// PathParser 实现 (SVG Path d 属性微语法)
// ==========================================

std::vector<PathCommand> PathParser::parse(const std::string& d) {
    std::vector<PathCommand> commands;
    Cursor c{ d, 0 };
    char lastCmd = '\0';

    while (!c.isEnd()) {
        skipWhitespace(c);
        if (c.isEnd()) break;

        char lookahead = c.peek();
        char cmdChar;
        
        // 如果是数字或负号开头，说明省略了指令名，使用上一个指令
        if (isCommand(lookahead)) {
            cmdChar = lookahead;
            c.advance();
        } else if (lastCmd != '\0') {
            // 省略指令逻辑 (Implicit commands)
            // 例: M 10 10 20 20 -> 第二对坐标自动视为 L
            cmdChar = (lastCmd == 'M') ? 'L' : (lastCmd == 'm' ? 'l' : lastCmd);
        } else {
            break; // 格式错误
        }

        PathCommand pc;
        pc.relative = std::islower(cmdChar);
        lastCmd = cmdChar;
        char typeChar = std::tolower(cmdChar);

        // 映射指令类型
        int argCount = 0;
        switch (typeChar) {
            case 'm': pc.type = PathCommandType::MoveTo; argCount = 2; break;
            case 'l': pc.type = PathCommandType::LineTo; argCount = 2; break;
            case 'h': pc.type = PathCommandType::HLineTo; argCount = 1; break;
            case 'v': pc.type = PathCommandType::VLineTo; argCount = 1; break;
            case 'c': pc.type = PathCommandType::CurveTo; argCount = 6; break;
            case 's': pc.type = PathCommandType::SmoothCurveTo; argCount = 4; break;
            case 'q': pc.type = PathCommandType::QuadTo; argCount = 4; break;
            case 't': pc.type = PathCommandType::SmoothQuadTo; argCount = 2; break;
            case 'z': pc.type = PathCommandType::ClosePath; argCount = 0; break;
            default: break;
        }

        for (int i = 0; i < argCount; ++i) {
            skipWhitespace(c);
            pc.args.push_back(parseNumber(c));
        }
        
        commands.push_back(pc);
        
        // 处理同一指令下连续多组参数 (如 M 1 1 2 2 3 3)
        skipWhitespace(c);
    }
    return commands;
}

void PathParser::skipWhitespace(Cursor& c) {
    while (!c.isEnd() && (std::isspace(c.peek()) || c.peek() == ',')) {
        c.advance();
    }
}

float PathParser::parseNumber(Cursor& c) {
    skipWhitespace(c);
    std::string s;
    bool hasDot = false;

    // 处理符号
    if (!c.isEnd() && (c.peek() == '+' || c.peek() == '-')) {
        s += c.peek();
        c.advance();
    }

    // 处理数字部分
    while (!c.isEnd()) {
        char ch = c.peek();
        if (std::isdigit(ch)) {
            s += ch;
            c.advance();
        } else if (ch == '.' && !hasDot) {
            hasDot = true;
            s += ch;
            c.advance();
        } else {
            break; // 碰到下一个数字的符号或非数字字符
        }
    }
    
    if (s.empty() || s == "-" || s == "+") return 0.0f;
    return std::stof(s);
}

bool PathParser::isCommand(char ch) {
    return std::isalpha(ch);
}

} // namespace tjsvg