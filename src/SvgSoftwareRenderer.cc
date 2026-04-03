#include "SvgSoftwareRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <sstream>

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
            ShapeType::Rect, getF("x"), getF("y"), getF("width"), getF("height"),
            0, 0, 0, parseColor(attrs.count("fill") ? attrs.at("fill") : "black"), {}
        });
    } 
    else if (node->tagName == "circle") {
        float cx = getF("cx"), cy = getF("cy"), r = getF("r");
        m_shapes.push_back({
            ShapeType::Circle, cx - r, cy - r, r * 2, r * 2,
            cx, cy, r, parseColor(attrs.count("fill") ? attrs.at("fill") : "black"), {}
        });
    }
    else if (node->tagName == "path") {
        std::string d = attrs.count("d") ? attrs.at("d") : "";
        std::vector<Point> points;
        std::stringstream ss(d);
        char cmd;
        float x, y;

        // 极简路径解析：支持 M (MoveTo), L (LineTo)
        while (ss >> cmd) {
            if (cmd == 'M' || cmd == 'L' || cmd == 'm' || cmd == 'l') {
                ss >> x >> y;
                points.push_back({x, y});
            }
        }

        if (!points.empty()) {
            // 计算 Path 的边界框以便优化渲染范围
            float minX = points[0].x, maxX = points[0].x, minY = points[0].y, maxY = points[0].y;
            for (const auto& p : points) {
                minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
                minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            }
            m_shapes.push_back({
                ShapeType::Path, minX, minY, maxX - minX, maxY - minY,
                0, 0, 0, parseColor(attrs.count("fill") ? attrs.at("fill") : "black"), points
            });
        }
    }

    for (auto& child : node->children) processNode(child);
}

void SvgSoftwareRenderer::render(int width, int height) {
    if (m_width != width || m_height != height) {
        m_width = width;
        m_height = height;
        m_frameBuffer.assign(width * height * 4, 255);
    }

    clear({255, 255, 255, 255});

    for (const auto& shape : m_shapes) {
        switch (shape.type) {
            case ShapeType::Rect:   drawRect(shape);   break;
            case ShapeType::Circle: drawCircle(shape); break;
            case ShapeType::Path:   drawPath(shape);   break;
        }
    }
}

void SvgSoftwareRenderer::clear(ColorRGBA color) {
    for (int i = 0; i < m_width * m_height; ++i) {
        m_frameBuffer[i * 4 + 0] = color.b;
        m_frameBuffer[i * 4 + 1] = color.g;
        m_frameBuffer[i * 4 + 2] = color.r;
        m_frameBuffer[i * 4 + 3] = color.a;
    }
}

void SvgSoftwareRenderer::setPixel(int x, int y, ColorRGBA color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return;
    int idx = (y * m_width + x) * 4;
    
    // 修改存储顺序为 BGRA 以匹配 Windows DIB
    m_frameBuffer[idx + 0] = color.b; // Blue
    m_frameBuffer[idx + 1] = color.g; // Green
    m_frameBuffer[idx + 2] = color.r; // Red
    m_frameBuffer[idx + 3] = color.a; // Alpha
}

void SvgSoftwareRenderer::drawRect(const Shape& rect) {
    for (int y = (int)rect.y; y < (int)(rect.y + rect.h); ++y) {
        for (int x = (int)rect.x; x < (int)(rect.x + rect.w); ++x) {
            setPixel(x, y, rect.color);
        }
    }
}

void SvgSoftwareRenderer::drawCircle(const Shape& circle) {
    float r_sq = circle.r * circle.r;
    for (int y = (int)circle.y; y < (int)(circle.y + circle.h); ++y) {
        for (int x = (int)circle.x; x < (int)(circle.x + circle.w); ++x) {
            float dx = (float)x - circle.cx;
            float dy = (float)y - circle.cy;
            if (dx * dx + dy * dy <= r_sq) setPixel(x, y, circle.color);
        }
    }
}

// 扫描线填充算法 (Scanline Fill)
void SvgSoftwareRenderer::drawPath(const Shape& path) {
    if (path.pathPoints.size() < 3) return;

    // 仅在边界框范围内进行扫描
    int y_start = (int)std::max(0.0f, path.y);
    int y_end = (int)std::min((float)m_height, path.y + path.h);

    for (int y = y_start; y < y_end; ++y) {
        std::vector<float> intersectX;
        size_t count = path.pathPoints.size();
        
        for (size_t i = 0; i < count; ++i) {
            const auto& p1 = path.pathPoints[i];
            const auto& p2 = path.pathPoints[(i + 1) % count]; // 闭合边

            // 检查扫描线是否穿过这条边
            if ((p1.y <= (float)y && p2.y > (float)y) || (p2.y <= (float)y && p1.y > (float)y)) {
                float x = p1.x + (float)(y - p1.y) * (p2.x - p1.x) / (p2.y - p1.y);
                intersectX.push_back(x);
            }
        }

        std::sort(intersectX.begin(), intersectX.end());

        // 根据 Even-Odd 规则配对填充
        for (size_t i = 0; i < intersectX.size(); i += 2) {
            if (i + 1 >= intersectX.size()) break;
            int x_left = (int)std::ceil(intersectX[i]);
            int x_right = (int)std::floor(intersectX[i+1]);
            for (int x = x_left; x <= x_right; ++x) {
                setPixel(x, y, path.color);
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