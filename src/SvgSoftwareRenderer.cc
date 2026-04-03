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
    auto getF = [&](const std::string& k, float def = 0.0f) { 
        return attrs.count(k) ? std::stof(attrs.at(k)) : def; 
    };

    bool hasFill = true;
    ColorRGBA fillColor = parseColor(attrs.count("fill") ? attrs.at("fill") : "black", &hasFill);
    
    bool hasStroke = false;
    ColorRGBA strokeColor = parseColor(attrs.count("stroke") ? attrs.at("stroke") : "none", &hasStroke);
    float sw = getF("stroke-width", 1.0f);

    Shape shape;
    shape.fillColor = fillColor;
    shape.strokeColor = strokeColor;
    shape.strokeWidth = sw;
    shape.hasFill = hasFill;
    shape.hasStroke = hasStroke;
    shape.isClosed = false; // 默认不闭合

    if (node->tagName == "rect") {
        shape.type = ShapeType::Rect;
        shape.rectX = getF("x"); shape.rectY = getF("y");
        shape.rectW = getF("width"); shape.rectH = getF("height");
        shape.isClosed = true; // 矩形总是闭合的
        shape.x = shape.rectX - sw; shape.y = shape.rectY - sw;
        shape.w = shape.rectW + sw * 2; shape.h = shape.rectH + sw * 2;
        m_shapes.push_back(shape);
    } 
    else if (node->tagName == "circle") {
        shape.type = ShapeType::Circle;
        shape.cx = getF("cx"); shape.cy = getF("cy"); shape.r = getF("r");
        shape.isClosed = true;
        shape.x = shape.cx - shape.r - sw; shape.y = shape.cy - shape.r - sw;
        shape.w = shape.h = (shape.r + sw) * 2;
        m_shapes.push_back(shape);
    }
    else if (node->tagName == "path") {
        shape.type = ShapeType::Path;
        std::string d = attrs.count("d") ? attrs.at("d") : "";
        // 简单处理：将逗号替换为空格方便解析
        std::replace(d.begin(), d.end(), ',', ' ');
        std::stringstream ss(d);
        char cmd; float x, y;
        
        while (ss >> cmd) {
            char lowerCmd = (char)tolower(cmd);
            if (lowerCmd == 'm' || lowerCmd == 'l') {
                if (ss >> x >> y) shape.pathPoints.push_back({x, y});
            } else if (lowerCmd == 'z') {
                shape.isClosed = true;
            }
        }

        if (!shape.pathPoints.empty()) {
            float minX = shape.pathPoints[0].x, maxX = minX, minY = shape.pathPoints[0].y, maxY = minY;
            for (const auto& p : shape.pathPoints) {
                minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
                minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            }
            shape.x = minX - sw; shape.y = minY - sw;
            shape.w = (maxX - minX) + sw * 2; shape.h = (maxY - minY) + sw * 2;
            m_shapes.push_back(shape);
        }
    }

    for (auto& child : node->children) processNode(child);
}

void SvgSoftwareRenderer::render(int width, int height) {
    if (m_width != width || m_height != height) {
        m_width = width; m_height = height;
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
    m_frameBuffer[idx + 0] = color.b;
    m_frameBuffer[idx + 1] = color.g;
    m_frameBuffer[idx + 2] = color.r;
    m_frameBuffer[idx + 3] = color.a;
}

float SvgSoftwareRenderer::pointToLineDist(Point p, Point a, Point b) {
    float l2 = pow(a.x - b.x, 2) + pow(a.y - b.y, 2);
    if (l2 == 0.0) return sqrt(pow(p.x - a.x, 2) + pow(p.y - a.y, 2));
    float t = std::max(0.0f, std::min(1.0f, ((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / l2));
    return sqrt(pow(p.x - (a.x + t * (b.x - a.x)), 2) + pow(p.y - (a.y + t * (b.y - a.y)), 2));
}

void SvgSoftwareRenderer::drawRect(const Shape& rect) {
    float hw = rect.strokeWidth / 2.0f;
    for (int y = (int)rect.y; y < (int)(rect.y + rect.h); ++y) {
        for (int x = (int)rect.x; x < (int)(rect.x + rect.w); ++x) {
            if (rect.hasFill && x >= rect.rectX && x < rect.rectX + rect.rectW && y >= rect.rectY && y < rect.rectY + rect.rectH) {
                setPixel(x, y, rect.fillColor);
            }
            if (rect.hasStroke) {
                Point p = {(float)x, (float)y};
                Point p1 = {rect.rectX, rect.rectY}, p2 = {rect.rectX + rect.rectW, rect.rectY};
                Point p3 = {rect.rectX + rect.rectW, rect.rectY + rect.rectH}, p4 = {rect.rectX, rect.rectY + rect.rectH};
                if (pointToLineDist(p, p1, p2) <= hw || pointToLineDist(p, p2, p3) <= hw || 
                    pointToLineDist(p, p3, p4) <= hw || pointToLineDist(p, p4, p1) <= hw) {
                    setPixel(x, y, rect.strokeColor);
                }
            }
        }
    }
}

void SvgSoftwareRenderer::drawCircle(const Shape& circle) {
    float hw = circle.strokeWidth / 2.0f;
    for (int y = (int)circle.y; y < (int)(circle.y + circle.h); ++y) {
        for (int x = (int)circle.x; x < (int)(circle.x + circle.w); ++x) {
            float dist = sqrt(pow(x - circle.cx, 2) + pow(y - circle.cy, 2));
            if (circle.hasFill && dist <= circle.r) setPixel(x, y, circle.fillColor);
            if (circle.hasStroke && std::abs(dist - circle.r) <= hw) setPixel(x, y, circle.strokeColor);
        }
    }
}

void SvgSoftwareRenderer::drawPath(const Shape& path) {
    if (path.pathPoints.size() < 2) return;

    // 1. 填充 (仅针对 3 个点以上的闭合或潜在闭合图形)
    if (path.hasFill && path.pathPoints.size() >= 3) {
        int y_start = (int)std::max(0.0f, path.y);
        int y_end = (int)std::min((float)m_height, path.y + path.h);
        for (int y = y_start; y < y_end; ++y) {
            std::vector<float> intersectX;
            size_t n = path.pathPoints.size();
            for (size_t i = 0; i < n; ++i) {
                const auto& p1 = path.pathPoints[i];
                const auto& p2 = path.pathPoints[(i + 1) % n];
                if ((p1.y <= (float)y && p2.y > (float)y) || (p2.y <= (float)y && p1.y > (float)y)) {
                    intersectX.push_back(p1.x + (float)(y - p1.y) * (p2.x - p1.x) / (p2.y - p1.y));
                }
            }
            std::sort(intersectX.begin(), intersectX.end());
            for (size_t i = 0; i < intersectX.size(); i += 2) {
                if (i + 1 >= intersectX.size()) break;
                for (int x = (int)std::ceil(intersectX[i]); x <= (int)std::floor(intersectX[i+1]); ++x) {
                    setPixel(x, y, path.fillColor);
                }
            }
        }
    }

    // 2. 描边 (核心修复：区分闭合与非闭合)
    if (path.hasStroke) {
        float hw = path.strokeWidth / 2.0f;
        size_t n = path.pathPoints.size();
        size_t numEdges = path.isClosed ? n : (n - 1); // 如果不闭合，边数比点数少1

        for (int y = (int)path.y; y < (int)(path.y + path.h); ++y) {
            for (int x = (int)path.x; x < (int)(path.x + path.w); ++x) {
                for (size_t i = 0; i < numEdges; ++i) {
                    Point p1 = path.pathPoints[i];
                    Point p2 = path.pathPoints[(i + 1) % n];
                    if (pointToLineDist({(float)x, (float)y}, p1, p2) <= hw) {
                        setPixel(x, y, path.strokeColor);
                        break;
                    }
                }
            }
        }
    }
}

ColorRGBA SvgSoftwareRenderer::parseColor(std::string s, bool* outHasColor) {
    if (outHasColor) *outHasColor = true;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    if (s == "none" || s == "") { if (outHasColor) *outHasColor = false; return {0,0,0,0}; }
    if (s == "red") return {255, 0, 0, 255};
    if (s == "blue") return {0, 0, 255, 255};
    if (s == "green") return {0, 128, 0, 255};
    if (s == "yellow") return {255, 255, 0, 255};
    if (s == "black") return {0, 0, 0, 255};
    if (s[0] == '#' && s.length() == 7) {
        uint32_t c = std::stoul(s.substr(1), nullptr, 16);
        return {(uint8_t)((c >> 16) & 0xFF), (uint8_t)((c >> 8) & 0xFF), (uint8_t)(c & 0xFF), 255};
    }
    return {0, 0, 0, 255};
}