#include "SvgRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <iterator>
using namespace tjsvg;
#pragma comment (lib,"Gdiplus.lib")

SvgRenderer::SvgRenderer() {
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&m_gdiplusToken, &gdiplusStartupInput, NULL);
}

SvgRenderer::~SvgRenderer() {
    Gdiplus::GdiplusShutdown(m_gdiplusToken);
}

bool SvgRenderer::loadFromFile(const std::string& filepath) {
    // 1. 读取文件内容
    std::ifstream file(filepath);
    if (!file.is_open()) return false;

    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    try {
        // 清空旧的形状数据
        m_shapes.clear();

        // 2. 词法分析 (Tokenizing)
        SvgLexer lexer(content);
        auto tokens = lexer.tokenize();

        // 3. 语法分析 (Parsing - 递归下降)
        SvgParser parser(tokens);
        std::shared_ptr<SvgElement> root = parser.parse();

        // 4. 遍历生成的树并填充绘制数据
        processNode(root);
        
    } catch (const std::exception& e) {
        // 在调试输出窗口显示错误信息
        OutputDebugStringA("SvgRenderer Error: ");
        OutputDebugStringA(e.what());
        OutputDebugStringA("\n");
        return false;
    }
    return true;
}

// 递归处理树节点，将 SvgElement 转换为内部 Shape
void SvgRenderer::processNode(std::shared_ptr<SvgElement> node) {
    if (!node) return;

    // 提取并解析当前节点的属性
    auto& attrs = node->attributes;
    auto getFloat = [&](const std::string& key) { 
        return attrs.count(key) ? std::stof(attrs.at(key)) : 0.0f; 
    };

    if (node->tagName == "rect") {
        float x = getFloat("x");
        float y = getFloat("y");
        float w = getFloat("width");
        float h = getFloat("height");
        Gdiplus::Color color = parseColor(attrs.count("fill") ? attrs.at("fill") : "black");
        
        m_shapes.push_back({ Shape::Rect, {x, y, w, h}, color });
    } 
    else if (node->tagName == "circle") {
        float cx = getFloat("cx");
        float cy = getFloat("cy");
        float r = getFloat("r");
        Gdiplus::Color color = parseColor(attrs.count("fill") ? attrs.at("fill") : "black");

        m_shapes.push_back({ Shape::Circle, {cx - r, cy - r, r * 2, r * 2}, color });
    }

    // 递归处理子节点（例如处理 <g> 标签下的内容）
    for (auto& child : node->children) {
        processNode(child);
    }
}

Gdiplus::Color SvgRenderer::parseColor(std::string colorStr) {
    // 简单的颜色名映射
    if (colorStr == "red") return Gdiplus::Color(255, 255, 0, 0);
    if (colorStr == "blue") return Gdiplus::Color(255, 0, 0, 255);
    if (colorStr == "green") return Gdiplus::Color(255, 0, 128, 0);
    if (colorStr == "black") return Gdiplus::Color(255, 0, 0, 0);
    if (colorStr == "none") return Gdiplus::Color(0, 0, 0, 0);

    // 处理十六进制格式如 #RRGGBB
    if (colorStr.length() == 7 && colorStr[0] == '#') {
        try {
            int r = std::stoi(colorStr.substr(1, 2), nullptr, 16);
            int g = std::stoi(colorStr.substr(3, 2), nullptr, 16);
            int b = std::stoi(colorStr.substr(5, 2), nullptr, 16);
            return Gdiplus::Color(255, r, g, b);
        } catch (...) {
            return Gdiplus::Color(255, 0, 0, 0);
        }
    }
    return Gdiplus::Color(255, 0, 0, 0);
}

void SvgRenderer::render(HDC hdc, int width, int height) {
    Gdiplus::Graphics graphics(hdc);
    
    // 开启抗锯齿，使圆形边缘平滑
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    
    // 绘制背景
    graphics.Clear(Gdiplus::Color(255, 255, 255));

    for (const auto& shape : m_shapes) {
        Gdiplus::SolidBrush brush(shape.color);
        if (shape.type == Shape::Circle) {
            graphics.FillEllipse(&brush, shape.bounds);
        } else {
            graphics.FillRectangle(&brush, shape.bounds);
        }
    }
}