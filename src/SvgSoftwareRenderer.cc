#include "SvgSoftwareRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <fstream>
#include <algorithm>
#include <cmath>

using namespace tjsvg;

SvgSoftwareRenderer::SvgSoftwareRenderer() {}
SvgSoftwareRenderer::~SvgSoftwareRenderer() {}

bool SvgSoftwareRenderer::loadFromFile(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) return false;
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    try {
        m_shapes.clear();
        SvgLexer lexer(content);
        SvgParser parser(lexer.tokenize());
        processNode(parser.parse());
    } catch (...) {
        return false;
    }
    return true;
}

void SvgSoftwareRenderer::processNode(std::shared_ptr<SvgElement> node) {
    if (!node) return;
    auto& attrs = node->attributes;
    auto getF = [&](const std::string& k) { return attrs.count(k) ? std::stof(attrs.at(k)) : 0.0f; };

    if (node->tagName == "rect") {
        m_shapes.push_back({
            ShapeType::Rect, 
            getF("x"), getF("y"), getF("width"), getF("height"),
            0, 0, 0, // 圆参数无效
            parseColor(attrs.count("fill") ? attrs.at("fill") : "black")
        });
    } else if (node->tagName == "circle") {
        float cx = getF("cx"), cy = getF("cy"), r = getF("r");
        m_shapes.push_back({
            ShapeType::Circle, 
            cx - r, cy - r, r * 2, r * 2, // 边界框
            cx, cy, r,
            parseColor(attrs.count("fill") ? attrs.at("fill") : "black")
        });
    }

    for (auto& child : node->children) processNode(child);
}

void SvgSoftwareRenderer::render(int width, int height) {
    if (m_width != width || m_height != height) {
        m_width = width;
        m_height = height;
        m_frameBuffer.assign(width * height * 4, 255); // 初始化为白色
    }

    clear({255, 255, 255, 255}); // 背景清空为白色

    for (const auto& shape : m_shapes) {
        if (shape.type == ShapeType::Rect) drawRect(shape);
        else if (shape.type == ShapeType::Circle) drawCircle(shape);
    }
}

void SvgSoftwareRenderer::clear(ColorRGBA color) {
    for (int i = 0; i < m_width * m_height; ++i) {
        m_frameBuffer[i * 4 + 0] = color.r;
        m_frameBuffer[i * 4 + 1] = color.g;
        m_frameBuffer[i * 4 + 2] = color.b;
        m_frameBuffer[i * 4 + 3] = color.a;
    }
}
void SvgSoftwareRenderer::setPixel(int x, int y, ColorRGBA color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return;
    int idx = (y * m_width + x) * 4;
    // 简单的 Alpha 混合逻辑 (Over 运算符)
    if (color.a == 255) {
        m_frameBuffer[idx + 0] = color.r;
        m_frameBuffer[idx + 1] = color.g;
        m_frameBuffer[idx + 2] = color.b;
    } else {
        float alpha = color.a / 255.0f;
        m_frameBuffer[idx + 0] = static_cast<uint8_t>(color.r * alpha + m_frameBuffer[idx + 0] * (1.0f - alpha));
        m_frameBuffer[idx + 1] = static_cast<uint8_t>(color.g * alpha + m_frameBuffer[idx + 1] * (1.0f - alpha));
        m_frameBuffer[idx + 2] = static_cast<uint8_t>(color.b * alpha + m_frameBuffer[idx + 2] * (1.0f - alpha));
    }
}

void SvgSoftwareRenderer::drawRect(const Shape& rect) {
    int x_start = (int)std::max(0.0f, rect.x);
    int y_start = (int)std::max(0.0f, rect.y);
    int x_end = (int)std::min((float)m_width, rect.x + rect.w);
    int y_end = (int)std::min((float)m_height, rect.y + rect.h);

    for (int y = y_start; y < y_end; ++y) {
        for (int x = x_start; x < x_end; ++x) {
            setPixel(x, y, rect.color);
        }
    }
}

void SvgSoftwareRenderer::drawCircle(const Shape& circle) {
    int x_start = (int)std::max(0.0f, circle.cx - circle.r);
    int y_start = (int)std::max(0.0f, circle.cy - circle.r);
    int x_end = (int)std::min((float)m_width, circle.cx + circle.r);
    int y_end = (int)std::min((float)m_height, circle.cy + circle.r);

    float r_sq = circle.r * circle.r;

    for (int y = y_start; y < y_end; ++y) {
        for (int x = x_start; x < x_end; ++x) {
            float dx = (float)x - circle.cx;
            float dy = (float)y - circle.cy;
            // 判断点是否在圆内：x^2 + y^2 <= r^2
            if (dx * dx + dy * dy <= r_sq) {
                setPixel(x, y, circle.color);
            }
        }
    }
}

ColorRGBA SvgSoftwareRenderer::parseColor(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    if (s == "red") return {255, 0, 0, 255};
    if (s == "blue") return {0, 0, 255, 255};
    if (s == "green") return {0, 128, 0, 255};
    if (s[0] == '#' && s.length() == 7) {
        uint32_t c = std::stoul(s.substr(1), nullptr, 16);
        return {(uint8_t)((c >> 16) & 0xFF), (uint8_t)((c >> 8) & 0xFF), (uint8_t)(c & 0xFF), 255};
    }
    return {0, 0, 0, 255};
}