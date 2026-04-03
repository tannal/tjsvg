#include "SvgParser.hpp"
#include <stdexcept>
#include <iostream>
using namespace tjsvg;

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
    // 过滤掉可能存在的 XML 声明 (<?xml...?>)
    while (!isAtEnd() && peek().type != TokenType::TagStart) {
        consume();
    }
    return parseElement();
}

std::shared_ptr<SvgElement> SvgParser::parseElement() {
    auto element = std::make_shared<SvgElement>();
    
    // 1. 解析标签名 <rect
    Token startToken = consume(); 
    if (startToken.type != TokenType::TagStart) return nullptr;
    element->tagName = startToken.text;

    // 2. 解析属性 key="value"
    parseAttributes(element);

    // 3. 处理标签结尾
    if (match(TokenType::Slash)) {
        // 自闭合标签 />
        expect(TokenType::TagEnd, "Expected '>' after '/'");
    } 
    else {
        expect(TokenType::TagEnd, "Expected '>'");

        // 4. 递归解析子元素，直到遇到对应的结束标签 </tagName>
        while (!isAtEnd()) {
            // 如果看到 </ 
            if (peek().type == TokenType::TagEnd && !peek().text.empty() && peek().text != ">") {
                // 这里的逻辑：我们在 Lexer 里把 </tag> 的 tag 放在了 TagEnd 的 text 里
                if (peek().text == element->tagName) {
                    consume(); // 消耗掉结束标签
                    break;
                }
            }
            
            if (peek().type == TokenType::TagStart) {
                auto child = parseElement();
                if (child) element->children.push_back(child);
            } else {
                consume(); // 跳过文本节点或其他杂质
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