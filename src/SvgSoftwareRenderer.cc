#include "SvgSoftwareRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iostream>

using namespace tjsvg;

SvgSoftwareRenderer::SvgSoftwareRenderer() 
    : m_width(0), m_height(0), m_zoom(1.0f), m_rotate(0.0f), m_tx(0.0f), m_ty(0.0f) {}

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
    } catch (const std::exception& e) {
        std::cerr << "SVG Parse Error: " << e.what() << std::endl;
        return false;
    }
    return true;
}

Point SvgSoftwareRenderer::transformPoint(Point p) const {
    // 应用 旋转 -> 缩放 -> 平移
    float s = std::sin(m_rotate);
    float c = std::cos(m_rotate);
    float rx = p.x * c - p.y * s;
    float ry = p.x * s + p.y * c;
    return { rx * m_zoom + m_tx, ry * m_zoom + m_ty };
}

void SvgSoftwareRenderer::sampleQuadraticBezier(Point p0, Point p1, Point p2, std::vector<Point>& outPoints, int segments) {
    for (int i = 1; i <= segments; ++i) {
        float t = (float)i / (float)segments;
        float invT = 1.0f - t;
        float x = invT * invT * p0.x + 2 * invT * t * p1.x + t * t * p2.x;
        float y = invT * invT * p0.y + 2 * invT * t * p1.y + t * t * p2.y;
        outPoints.push_back({x, y});
    }
}

void SvgSoftwareRenderer::sampleCubicBezier(Point p0, Point p1, Point p2, Point p3, std::vector<Point>& outPoints, int segments) {
    for (int i = 1; i <= segments; ++i) {
        float t = (float)i / (float)segments;
        float invT = 1.0f - t;
        float b0 = invT * invT * invT;
        float b1 = 3 * invT * invT * t;
        float b2 = 3 * invT * t * t;
        float b3 = t * t * t;
        float x = b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x;
        float y = b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y;
        outPoints.push_back({x, y});
    }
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

    if (node->tagName == "rect") {
        shape.type = ShapeType::Rect;
        shape.rectX = getF("x"); shape.rectY = getF("y");
        shape.rectW = getF("width"); shape.rectH = getF("height");
        shape.isClosed = true;
        m_shapes.push_back(shape);
    } 
    else if (node->tagName == "circle") {
        shape.type = ShapeType::Circle;
        shape.cx = getF("cx"); shape.cy = getF("cy"); shape.r = getF("r");
        shape.isClosed = true;
        m_shapes.push_back(shape);
    }
    else if (node->tagName == "path") {
        shape.type = ShapeType::Path;
        std::string d = attrs.count("d") ? attrs.at("d") : "";
        std::replace(d.begin(), d.end(), ',', ' ');
        std::stringstream ss(d);
        char cmd;
        Point cur = {0, 0}, subStart = {0, 0};
        
        while (ss >> cmd) {
            bool isRelative = islower(cmd);
            char lowerCmd = (char)tolower(cmd);

            if (lowerCmd == 'm') {
                Point p; ss >> p.x >> p.y;
                if (isRelative) { p.x += cur.x; p.y += cur.y; }
                cur = p; subStart = p;
                shape.pathPoints.push_back(cur);
            } else if (lowerCmd == 'l') {
                Point p; ss >> p.x >> p.y;
                if (isRelative) { p.x += cur.x; p.y += cur.y; }
                cur = p;
                shape.pathPoints.push_back(cur);
            } else if (lowerCmd == 'q') {
                Point p1, p2; ss >> p1.x >> p1.y >> p2.x >> p2.y;
                if (isRelative) { p1.x += cur.x; p1.y += cur.y; p2.x += cur.x; p2.y += cur.y; }
                sampleQuadraticBezier(cur, p1, p2, shape.pathPoints, 20);
                cur = p2;
            } else if (lowerCmd == 'c') {
                Point p1, p2, p3; ss >> p1.x >> p1.y >> p2.x >> p2.y >> p3.x >> p3.y;
                if (isRelative) { 
                    p1.x += cur.x; p1.y += cur.y; 
                    p2.x += cur.x; p2.y += cur.y; 
                    p3.x += cur.x; p3.y += cur.y; 
                }
                sampleCubicBezier(cur, p1, p2, p3, shape.pathPoints, 30);
                cur = p3;
            } else if (lowerCmd == 'z') {
                shape.isClosed = true;
                cur = subStart;
            }
        }
        if (!shape.pathPoints.empty()) m_shapes.push_back(shape);
    }

    for (auto& child : node->children) processNode(child);
}

void SvgSoftwareRenderer::render(int width, int height) {
    if (m_width != width || m_height != height) {
        m_width = width; m_height = height;
        m_frameBuffer.assign(width * height * 4, 255);
    }
    clear({255, 255, 255, 255});

    for (auto& shape : m_shapes) {
        // 创建一个用于渲染的临时拷贝，应用变换
        Shape s = shape;
        s.strokeWidth = shape.strokeWidth * m_zoom;

        if (s.type == ShapeType::Rect) {
            Point p1 = transformPoint({shape.rectX, shape.rectY});
            Point p2 = transformPoint({shape.rectX + shape.rectW, shape.rectY + shape.rectH});
            s.rectX = std::min(p1.x, p2.x); s.rectY = std::min(p1.y, p2.y);
            s.rectW = std::abs(p1.x - p2.x); s.rectH = std::abs(p1.y - p2.y);
            s.x = s.rectX - s.strokeWidth; s.y = s.rectY - s.strokeWidth;
            s.w = s.rectW + s.strokeWidth * 2; s.h = s.rectH + s.strokeWidth * 2;
            drawRect(s);
        } 
        else if (s.type == ShapeType::Circle) {
            Point center = transformPoint({shape.cx, shape.cy});
            s.cx = center.x; s.cy = center.y;
            s.r = shape.r * m_zoom;
            s.x = s.cx - s.r - s.strokeWidth; s.y = s.cy - s.r - s.strokeWidth;
            s.w = s.h = (s.r + s.strokeWidth) * 2;
            drawCircle(s);
        }
        else if (s.type == ShapeType::Path) {
            for (auto& pt : s.pathPoints) pt = transformPoint(pt);
            
            float minX = s.pathPoints[0].x, maxX = minX, minY = s.pathPoints[0].y, maxY = minY;
            for (const auto& p : s.pathPoints) {
                minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
                minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            }
            s.x = minX - s.strokeWidth; s.y = minY - s.strokeWidth;
            s.w = (maxX - minX) + s.strokeWidth * 2; s.h = (maxY - minY) + s.strokeWidth * 2;
            drawPath(s);
        }
    }
}

void SvgSoftwareRenderer::clear(ColorRGBA color) {
    for (int i = 0; i < m_width * m_height; ++i) {
        int idx = i * 4;
        m_frameBuffer[idx + 0] = color.b;
        m_frameBuffer[idx + 1] = color.g;
        m_frameBuffer[idx + 2] = color.r;
        m_frameBuffer[idx + 3] = color.a;
    }
}

void SvgSoftwareRenderer::setPixel(int x, int y, ColorRGBA color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height || color.a == 0) return;
    int idx = (y * m_width + x) * 4;
    
    // 简易 Alpha 混合
    if (color.a == 255) {
        m_frameBuffer[idx + 0] = color.b;
        m_frameBuffer[idx + 1] = color.g;
        m_frameBuffer[idx + 2] = color.r;
    } else {
        float alpha = color.a / 255.0f;
        m_frameBuffer[idx + 0] = (uint8_t)(color.b * alpha + m_frameBuffer[idx+0] * (1.0f - alpha));
        m_frameBuffer[idx + 1] = (uint8_t)(color.g * alpha + m_frameBuffer[idx+1] * (1.0f - alpha));
        m_frameBuffer[idx + 2] = (uint8_t)(color.r * alpha + m_frameBuffer[idx+2] * (1.0f - alpha));
    }
}

float SvgSoftwareRenderer::pointToLineDist(Point p, Point a, Point b) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float l2 = dx*dx + dy*dy;
    if (l2 == 0.0) return std::sqrt(std::pow(p.x - a.x, 2) + std::pow(p.y - a.y, 2));
    float t = std::max(0.0f, std::min(1.0f, ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2));
    return std::sqrt(std::pow(p.x - (a.x + t * dx), 2) + std::pow(p.y - (a.y + t * dy), 2));
}

void SvgSoftwareRenderer::drawRect(const Shape& rect) {
    float hw = rect.strokeWidth / 2.0f;
    int x_start = std::max(0, (int)rect.x), x_end = std::min(m_width, (int)(rect.x + rect.w + 1));
    int y_start = std::max(0, (int)rect.y), y_end = std::min(m_height, (int)(rect.y + rect.h + 1));

    for (int y = y_start; y < y_end; ++y) {
        for (int x = x_start; x < x_end; ++x) {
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
    int x_start = std::max(0, (int)circle.x), x_end = std::min(m_width, (int)(circle.x + circle.w + 1));
    int y_start = std::max(0, (int)circle.y), y_end = std::min(m_height, (int)(circle.y + circle.h + 1));

    for (int y = y_start; y < y_end; ++y) {
        for (int x = x_start; x < x_end; ++x) {
            float dist = std::sqrt(std::pow(x - circle.cx, 2) + std::pow(y - circle.cy, 2));
            if (circle.hasFill && dist <= circle.r) setPixel(x, y, circle.fillColor);
            if (circle.hasStroke && std::abs(dist - circle.r) <= hw) setPixel(x, y, circle.strokeColor);
        }
    }
}

void SvgSoftwareRenderer::drawPath(const Shape& path) {
    if (path.pathPoints.size() < 2) return;

    if (path.hasFill && path.pathPoints.size() >= 3) {
        int y_start = std::max(0, (int)path.y), y_end = std::min(m_height, (int)(path.y + path.h + 1));
        for (int y = y_start; y < y_end; ++y) {
            std::vector<float> intersectX;
            float fy = (float)y + 0.5f; // 使用像素中心
            size_t n = path.pathPoints.size();
            for (size_t i = 0; i < n; ++i) {
                const auto& p1 = path.pathPoints[i];
                const auto& p2 = path.pathPoints[(i + 1) % n];
                if ((p1.y <= fy && p2.y > fy) || (p2.y <= fy && p1.y > fy)) {
                    intersectX.push_back(p1.x + (fy - p1.y) * (p2.x - p1.x) / (p2.y - p1.y));
                }
            }
            std::sort(intersectX.begin(), intersectX.end());
            for (size_t i = 0; i + 1 < intersectX.size(); i += 2) {
                int x_left = (int)std::ceil(intersectX[i]);
                int x_right = (int)std::floor(intersectX[i+1]);
                for (int x = std::max(0, x_left); x <= std::min(m_width-1, x_right); ++x) {
                    setPixel(x, y, path.fillColor);
                }
            }
        }
    }

    if (path.hasStroke) {
        float hw = path.strokeWidth / 2.0f;
        int x_start = std::max(0, (int)path.x), x_end = std::min(m_width, (int)(path.x + path.w + 1));
        int y_start = std::max(0, (int)path.y), y_end = std::min(m_height, (int)(path.y + path.h + 1));
        size_t n = path.pathPoints.size();
        size_t numEdges = path.isClosed ? n : (n - 1);

        for (int y = y_start; y < y_end; ++y) {
            for (int x = x_start; x < x_end; ++x) {
                for (size_t i = 0; i < numEdges; ++i) {
                    if (pointToLineDist({(float)x, (float)y}, path.pathPoints[i], path.pathPoints[(i + 1) % n]) <= hw) {
                        setPixel(x, y, path.strokeColor);
                        break;
                    }
                }
            }
        }
    }
}

SvgSoftwareRenderer::Bounds SvgSoftwareRenderer::getContentBounds() const {
    if (m_shapes.empty()) return {0, 0, 0, 0};

    float minX = 1e10f, minY = 1e10f, maxX = -1e10f, maxY = -1e10f;
    for (const auto& s : m_shapes) {
        float left, top, right, bottom;
        if (s.type == ShapeType::Rect) {
            left = s.rectX; top = s.rectY;
            right = s.rectX + s.rectW; bottom = s.rectY + s.rectH;
        } else if (s.type == ShapeType::Circle) {
            left = s.cx - s.r; top = s.cy - s.r;
            right = s.cx + s.r; bottom = s.cy + s.r;
        } else { // Path
            if (s.pathPoints.empty()) continue;
            left = s.pathPoints[0].x; right = left;
            top = s.pathPoints[0].y; bottom = top;
            for (const auto& p : s.pathPoints) {
                left = std::min(left, p.x); right = std::max(right, p.x);
                top = std::min(top, p.y); bottom = std::max(bottom, p.y);
            }
        }
        minX = std::min(minX, left); maxX = std::max(maxX, right);
        minY = std::min(minY, top); maxY = std::max(maxY, bottom);
    }
    return {minX, minY, maxX, maxY};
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
    if (s == "white") return {255, 255, 255, 255};
    if (s[0] == '#' && (s.length() == 7 || s.length() == 4)) {
        try {
            if (s.length() == 4) {
                uint8_t r = std::stoul(s.substr(1,1), nullptr, 16);
                uint8_t g = std::stoul(s.substr(2,1), nullptr, 16);
                uint8_t b = std::stoul(s.substr(3,1), nullptr, 16);
                return {(uint8_t)(r*17), (uint8_t)(g*17), (uint8_t)(b*17), 255};
            }
            uint32_t c = std::stoul(s.substr(1), nullptr, 16);
            return {(uint8_t)((c >> 16) & 0xFF), (uint8_t)((c >> 8) & 0xFF), (uint8_t)(c & 0xFF), 255};
        } catch(...) {}
    }
    return {0, 0, 0, 255};
}