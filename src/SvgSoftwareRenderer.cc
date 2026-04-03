#include "SvgSoftwareRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iostream>

using namespace tjsvg;

static constexpr float PI = 3.14159265358979323846f;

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
    return (m_shapes.size() > 0);
}

Point SvgSoftwareRenderer::transformPoint(Point p) const {
    // 先旋转，再缩放，后平移
    float s = std::sin(m_rotate);
    float c = std::cos(m_rotate);
    float rx = p.x * c - p.y * s;
    float ry = p.x * s + p.y * c;
    return { rx * m_zoom + m_tx, ry * m_zoom + m_ty };
}

// ============================================================
//  贝塞尔曲线采样修复
// ============================================================

void SvgSoftwareRenderer::sampleQuadraticBezier(
        Point p0, Point p1, Point p2,
        std::vector<Point>& out, int segments) {
    for (int i = 1; i <= segments; ++i) {
        float t    = static_cast<float>(i) / segments;
        float invT = 1.0f - t;
        // B(t) = (1-t)^2*P0 + 2(1-t)t*P1 + t^2*P2
        out.push_back({
            invT * invT * p0.x + 2.0f * invT * t * p1.x + t * t * p2.x,
            invT * invT * p0.y + 2.0f * invT * t * p1.y + t * t * p2.y
        });
    }
}

void SvgSoftwareRenderer::sampleCubicBezier(
        Point p0, Point p1, Point p2, Point p3,
        std::vector<Point>& out, int segments) {
    for (int i = 1; i <= segments; ++i) {
        float t    = static_cast<float>(i) / segments;
        float invT = 1.0f - t;
        float b0   = invT * invT * invT;
        float b1   = 3.0f * invT * invT * t;
        float b2   = 3.0f * invT * t   * t;
        float b3   = t   * t   * t;
        out.push_back({
            b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
            b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y
        });
    }
}

// ============================================================
//  SVG 弧线采样修复
// ============================================================

void SvgSoftwareRenderer::sampleArc(
        Point p0, float rx, float ry, float xAxisRotationDeg,
        bool largeArc, bool sweep, Point p1,
        std::vector<Point>& out, int segmentsPerQuarter) {

    if (std::abs(rx) < 1e-6f || std::abs(ry) < 1e-6f) {
        out.push_back(p1);
        return;
    }

    float phi = xAxisRotationDeg * PI / 180.0f;
    float cosPhi = std::cos(phi), sinPhi = std::sin(phi);

    float dx = (p0.x - p1.x) * 0.5f;
    float dy = (p0.y - p1.y) * 0.5f;
    float x1p =  cosPhi * dx + sinPhi * dy;
    float y1p = -sinPhi * dx + cosPhi * dy;

    rx = std::abs(rx); ry = std::abs(ry);
    float lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1.0f) {
        rx *= std::sqrt(lambda);
        ry *= std::sqrt(lambda);
    }

    float rxSq = rx * rx, rySq = ry * ry;
    float x1pSq = x1p * x1p, y1pSq = y1p * y1p;
    float sign = (largeArc == sweep) ? -1.0f : 1.0f;
    float num = std::max(0.0f, (rxSq * rySq - rxSq * y1pSq - rySq * x1pSq));
    float den = rxSq * y1pSq + rySq * x1pSq;
    float factor = sign * std::sqrt(num / den);

    float cxp = factor * rx * y1p / ry;
    float cyp = factor * -ry * x1p / rx;

    float cx = cosPhi * cxp - sinPhi * cyp + (p0.x + p1.x) * 0.5f;
    float cy = sinPhi * cxp + cosPhi * cyp + (p0.y + p1.y) * 0.5f;

    auto angle = [](float ux, float uy, float vx, float vy) {
        float dot = ux * vx + uy * vy;
        float len = std::sqrt(ux * ux + uy * uy) * std::sqrt(vx * vx + vy * vy);
        float a = std::acos(std::max(-1.0f, std::min(1.0f, dot / len)));
        if (ux * vy - uy * vx < 0) a = -a;
        return a;
    };

    float startAngle = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry);
    float deltaAngle = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);

    if (!sweep && deltaAngle > 0) deltaAngle -= 2 * PI;
    if (sweep && deltaAngle < 0) deltaAngle += 2 * PI;

    int totalSegs = std::max(2, (int)(std::ceil(std::abs(deltaAngle) / (PI / 2.0f)) * segmentsPerQuarter));
    for (int i = 1; i <= totalSegs; ++i) {
        float a = startAngle + deltaAngle * (float)i / totalSegs;
        out.push_back({
            cosPhi * rx * std::cos(a) - sinPhi * ry * std::sin(a) + cx,
            sinPhi * rx * std::cos(a) + cosPhi * ry * std::sin(a) + cy
        });
    }
}

// ============================================================
//  路径解析状态机修复
// ============================================================

static bool skipDelimiters(std::istream& ss) {
    while (true) {
        int c = ss.peek();
        if (c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r') ss.get();
        else break;
    }
    return ss.peek() != EOF;
}

void SvgSoftwareRenderer::parsePath(const std::string& d, Shape& baseShape) {
    std::istringstream ss(d);
    char cmd = '\0', lastCmd = '\0';
    Point cur = {0, 0}, subStart = {0, 0};
    Point lastCubicCtrl = {0, 0}, lastQuadCtrl = {0, 0};
    std::vector<Point> subPoints;
    bool subClosed = false;

    auto flush = [&]() {
        if (subPoints.empty()) return;
        Shape s = baseShape;
        s.type = ShapeType::Path;
        s.pathPoints = subPoints;
        s.isClosed = subClosed;
        m_shapes.push_back(s);
        subPoints.clear();
        subClosed = false;
    };

    while (skipDelimiters(ss)) {
        if (std::isalpha(ss.peek())) {
            ss >> cmd;
        } else if (lastCmd == '\0') {
            break; // 无效起始
        }

        bool rel = std::islower(cmd);
        char type = std::tolower(cmd);

        auto toAbs = [&](float x, float y) -> Point {
            return rel ? Point{x + cur.x, y + cur.y} : Point{x, y};
        };

        if (type == 'm') {
            flush();
            float x, y; ss >> x >> y;
            cur = toAbs(x, y);
            subStart = cur;
            subPoints.push_back(cur);
            cmd = rel ? 'l' : 'L'; // M 之后如果是坐标对，视为 L
        } 
        else if (type == 'l') {
            float x, y; ss >> x >> y;
            cur = toAbs(x, y);
            subPoints.push_back(cur);
        }
        else if (type == 'h') {
            float x; ss >> x;
            cur.x = rel ? cur.x + x : x;
            subPoints.push_back(cur);
        }
        else if (type == 'v') {
            float y; ss >> y;
            cur.y = rel ? cur.y + y : y;
            subPoints.push_back(cur);
        }
        else if (type == 'c') {
            float x1, y1, x2, y2, x, y;
            ss >> x1 >> y1 >> x2 >> y2 >> x >> y;
            Point p1 = toAbs(x1, y1), p2 = toAbs(x2, y2), p3 = toAbs(x, y);
            sampleCubicBezier(cur, p1, p2, p3, subPoints, 25);
            lastCubicCtrl = p2; cur = p3;
        }
        else if (type == 's') {
            float x2, y2, x, y; ss >> x2 >> y2 >> x >> y;
            Point p1 = (std::tolower(lastCmd) == 'c' || std::tolower(lastCmd) == 's') 
                       ? Point{2*cur.x - lastCubicCtrl.x, 2*cur.y - lastCubicCtrl.y} : cur;
            Point p2 = toAbs(x2, y2), p3 = toAbs(x, y);
            sampleCubicBezier(cur, p1, p2, p3, subPoints, 25);
            lastCubicCtrl = p2; cur = p3;
        }
        else if (type == 'q') {
            float x1, y1, x, y; ss >> x1 >> y1 >> x >> y;
            Point p1 = toAbs(x1, y1), p2 = toAbs(x, y);
            sampleQuadraticBezier(cur, p1, p2, subPoints, 20);
            lastQuadCtrl = p1; cur = p2;
        }
        else if (type == 't') {
            float x, y; ss >> x >> y;
            Point p1 = (std::tolower(lastCmd) == 'q' || std::tolower(lastCmd) == 't')
                       ? Point{2*cur.x - lastQuadCtrl.x, 2*cur.y - lastQuadCtrl.y} : cur;
            Point p2 = toAbs(x, y);
            sampleQuadraticBezier(cur, p1, p2, subPoints, 20);
            lastQuadCtrl = p1; cur = p2;
        }
        else if (type == 'a') {
            float rx, ry, rot, x, y; int laf, swf;
            ss >> rx >> ry >> rot >> laf >> swf >> x >> y;
            Point p1 = toAbs(x, y);
            sampleArc(cur, rx, ry, rot, laf!=0, swf!=0, p1, subPoints, 8);
            cur = p1;
        }
        else if (type == 'z') {
            if (!subPoints.empty() && (std::abs(cur.x - subStart.x) > 1e-3f || std::abs(cur.y - subStart.y) > 1e-3f))
                subPoints.push_back(subStart);
            subClosed = true;
            cur = subStart;
            flush();
        }
        lastCmd = cmd;
    }
    flush();
}

// ============================================================
//  渲染管线修复
// ============================================================

void SvgSoftwareRenderer::render(int width, int height) {
    if (m_width != width || m_height != height) {
        m_width = width; m_height = height;
        m_frameBuffer.assign(width * height * 4, 255);
    }
    clear({255, 255, 255, 255}); // 背景白色

    for (auto& shape : m_shapes) {
        if (shape.type == ShapeType::Rect) drawRect(shape);
        else if (shape.type == ShapeType::Circle) drawCircle(shape);
        else if (shape.type == ShapeType::Path) drawPath(shape);
    }
}

void SvgSoftwareRenderer::clear(ColorRGBA color) {
    for (int i = 0; i < m_width * m_height; ++i) {
        m_frameBuffer[i*4 + 0] = color.b;
        m_frameBuffer[i*4 + 1] = color.g;
        m_frameBuffer[i*4 + 2] = color.r;
        m_frameBuffer[i*4 + 3] = color.a;
    }
}

void SvgSoftwareRenderer::setPixel(int x, int y, ColorRGBA color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height || color.a == 0) return;
    int idx = (y * m_width + x) * 4;
    if (color.a == 255) {
        m_frameBuffer[idx + 0] = color.b;
        m_frameBuffer[idx + 1] = color.g;
        m_frameBuffer[idx + 2] = color.r;
    } else {
        float a = color.a / 255.0f;
        m_frameBuffer[idx + 0] = (uint8_t)(color.b * a + m_frameBuffer[idx+0] * (1-a));
        m_frameBuffer[idx + 1] = (uint8_t)(color.g * a + m_frameBuffer[idx+1] * (1-a));
        m_frameBuffer[idx + 2] = (uint8_t)(color.r * a + m_frameBuffer[idx+2] * (1-a));
    }
}

void SvgSoftwareRenderer::drawPath(const Shape& path) {
    if (path.pathPoints.empty()) return;
    std::vector<Point> screenPts;
    for (const auto& p : path.pathPoints) screenPts.push_back(transformPoint(p));

    if (path.hasFill && screenPts.size() >= 3)
        fillPathEvenOdd(screenPts, path.fillColor);

    if (path.hasStroke)
        strokePath(screenPts, path.strokeColor, path.strokeWidth * m_zoom, path.isClosed);
}

void SvgSoftwareRenderer::fillPathEvenOdd(const std::vector<Point>& points, ColorRGBA color) {
    std::vector<Edge> edges;
    for (size_t i = 0; i < points.size(); ++i) {
        Point p1 = points[i], p2 = points[(i + 1) % points.size()];
        if (std::abs(p1.y - p2.y) < 1e-4f) continue;
        Edge e;
        e.yMin = std::min(p1.y, p2.y);
        e.yMax = std::max(p1.y, p2.y);
        e.xAtYMin = (p1.y < p2.y) ? p1.x : p2.x;
        e.slopeInv = (p2.x - p1.x) / (p2.y - p1.y);
        edges.push_back(e);
    }
    if (edges.empty()) return;

    float minY = points[0].y, maxY = minY;
    for (auto& p : points) { minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }

    int y0 = std::max(0, (int)std::floor(minY)), y1 = std::min(m_height-1, (int)std::ceil(maxY));
    for (int y = y0; y <= y1; ++y) {
        float py = y + 0.5f;
        std::vector<float> xs;
        for (const auto& e : edges) {
            if (py >= e.yMin && py < e.yMax)
                xs.push_back(e.xAtYMin + (py - e.yMin) * e.slopeInv);
        }
        std::sort(xs.begin(), xs.end());
        for (size_t i = 0; i + 1 < xs.size(); i += 2) {
            int xStart = std::max(0, (int)std::ceil(xs[i]));
            int xEnd = std::min(m_width-1, (int)std::floor(xs[i+1]));
            for (int x = xStart; x <= xEnd; ++x) setPixel(x, y, color);
        }
    }
}

void SvgSoftwareRenderer::strokePath(const std::vector<Point>& points, ColorRGBA color, float width, bool closed) {
    if (points.size() < 2) return;
    float hw = width * 0.5f;
    auto distSq = [&](Point p, Point a, Point b) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float l2 = dx*dx + dy*dy;
        if (l2 < 1e-6f) return (p.x-a.x)*(p.x-a.x) + (p.y-a.y)*(p.y-a.y);
        float t = std::max(0.0f, std::min(1.0f, ((p.x-a.x)*dx + (p.y-a.y)*dy) / l2));
        float nx = a.x + t*dx, ny = a.y + t*dy;
        return (p.x-nx)*(p.x-nx) + (p.y-ny)*(p.y-ny);
    };

    float minX = points[0].x, maxX = minX, minY = points[0].y, maxY = minY;
    for (auto& p : points) {
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
    }

    int x0 = std::max(0, (int)(minX - hw)), x1 = std::min(m_width-1, (int)(maxX + hw));
    int y0 = std::max(0, (int)(minY - hw)), y1 = std::min(m_height-1, (int)(maxY + hw));
    float hwSq = hw * hw;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            Point p = {(float)x, (float)y};
            size_t count = closed ? points.size() : points.size() - 1;
            for (size_t i = 0; i < count; ++i) {
                if (distSq(p, points[i], points[(i+1)%points.size()]) <= hwSq) {
                    setPixel(x, y, color);
                    break;
                }
            }
        }
    }
}

void SvgSoftwareRenderer::processNode(std::shared_ptr<SvgElement> node) {
    if (!node) return;
    auto getAttr = [&](const std::string& k, std::string def="") { return node->attributes.count(k) ? node->attributes.at(k) : def; };
    
    Shape s;
    s.fillColor = parseColor(getAttr("fill", "black"), &s.hasFill);
    s.strokeColor = parseColor(getAttr("stroke", "none"), &s.hasStroke);
    s.strokeWidth = std::stof(getAttr("stroke-width", "1"));

    if (node->tagName == "rect") {
        s.type = ShapeType::Rect;
        s.rectX = std::stof(getAttr("x", "0")); s.rectY = std::stof(getAttr("y", "0"));
        s.rectW = std::stof(getAttr("width", "0")); s.rectH = std::stof(getAttr("height", "0"));
        m_shapes.push_back(s);
    } else if (node->tagName == "circle") {
        s.type = ShapeType::Circle;
        s.cx = std::stof(getAttr("cx", "0")); s.cy = std::stof(getAttr("cy", "0"));
        s.r = std::stof(getAttr("r", "0"));
        m_shapes.push_back(s);
    } else if (node->tagName == "path") {
        parsePath(getAttr("d"), s);
    }

    for (auto& child : node->children) processNode(child);
}

void SvgSoftwareRenderer::drawRect(const Shape& rect) {
    std::vector<Point> pts = { {rect.rectX, rect.rectY}, {rect.rectX+rect.rectW, rect.rectY}, 
                               {rect.rectX+rect.rectW, rect.rectY+rect.rectH}, {rect.rectX, rect.rectY+rect.rectH} };
    Shape s = rect; s.type = ShapeType::Path; s.pathPoints = pts; s.isClosed = true;
    drawPath(s);
}

void SvgSoftwareRenderer::drawCircle(const Shape& circle) {
    Point c = transformPoint({circle.cx, circle.cy});
    float r = circle.r * m_zoom, hw = (circle.strokeWidth * m_zoom) * 0.5f;
    int x0 = std::max(0, (int)(c.x-r-hw)), x1 = std::min(m_width-1, (int)(c.x+r+hw));
    int y0 = std::max(0, (int)(c.y-r-hw)), y1 = std::min(m_height-1, (int)(c.y+r+hw));
    for (int y=y0; y<=y1; ++y) {
        for (int x=x0; x<=x1; ++x) {
            float d = std::sqrt((x-c.x)*(x-c.x) + (y-c.y)*(y-c.y));
            if (circle.hasFill && d <= r) setPixel(x, y, circle.fillColor);
            if (circle.hasStroke && std::abs(d-r) <= hw) setPixel(x, y, circle.strokeColor);
        }
    }
}

// ============================================================
//  包围盒
// ============================================================

SvgSoftwareRenderer::Bounds SvgSoftwareRenderer::getContentBounds() const {
    if (m_shapes.empty()) return {0, 0, 0, 0};
    float minX = 1e10f, minY = 1e10f, maxX = -1e10f, maxY = -1e10f;

    for (const auto& s : m_shapes) {
        float l, t, r, b;
        if (s.type == ShapeType::Rect) {
            l = s.rectX; t = s.rectY;
            r = s.rectX + s.rectW; b = s.rectY + s.rectH;
        } else if (s.type == ShapeType::Circle) {
            l = s.cx - s.r; t = s.cy - s.r;
            r = s.cx + s.r; b = s.cy + s.r;
        } else {
            if (s.pathPoints.empty()) continue;
            l = r = s.pathPoints[0].x;
            t = b = s.pathPoints[0].y;
            for (const auto& p : s.pathPoints) {
                l = std::min(l, p.x); r = std::max(r, p.x);
                t = std::min(t, p.y); b = std::max(b, p.y);
            }
        }
        minX = std::min(minX, l); maxX = std::max(maxX, r);
        minY = std::min(minY, t); maxY = std::max(maxY, b);
    }
    return {minX, minY, maxX, maxY};
}

// ============================================================
//  颜色解析
// ============================================================

ColorRGBA SvgSoftwareRenderer::parseColor(std::string s, bool* outHasColor) {
    if (outHasColor) *outHasColor = true;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    if (s == "none" || s.empty()) {
        if (outHasColor) *outHasColor = false;
        return {0, 0, 0, 0};
    }
    // 命名颜色（可按需扩充）
    static const struct { const char* name; ColorRGBA c; } namedColors[] = {
        {"black",   {0,   0,   0,   255}},
        {"white",   {255, 255, 255, 255}},
        {"red",     {255, 0,   0,   255}},
        {"green",   {0,   128, 0,   255}},
        {"blue",    {0,   0,   255, 255}},
        {"yellow",  {255, 255, 0,   255}},
        {"cyan",    {0,   255, 255, 255}},
        {"magenta", {255, 0,   255, 255}},
        {"orange",  {255, 165, 0,   255}},
        {"purple",  {128, 0,   128, 255}},
        {"gray",    {128, 128, 128, 255}},
        {"grey",    {128, 128, 128, 255}},
        {"pink",    {255, 192, 203, 255}},
        {"brown",   {165, 42,  42,  255}},
    };
    for (const auto& nc : namedColors)
        if (s == nc.name) return nc.c;

    // #RGB 或 #RRGGBB
    if (s.size() >= 1 && s[0] == '#') {
        try {
            if (s.size() == 4) {
                uint8_t rv = static_cast<uint8_t>(std::stoul(s.substr(1,1), nullptr, 16));
                uint8_t gv = static_cast<uint8_t>(std::stoul(s.substr(2,1), nullptr, 16));
                uint8_t bv = static_cast<uint8_t>(std::stoul(s.substr(3,1), nullptr, 16));
                return {static_cast<uint8_t>(rv*17),
                        static_cast<uint8_t>(gv*17),
                        static_cast<uint8_t>(bv*17), 255};
            }
            if (s.size() == 7) {
                uint32_t c = static_cast<uint32_t>(std::stoul(s.substr(1), nullptr, 16));
                return {static_cast<uint8_t>((c >> 16) & 0xFF),
                        static_cast<uint8_t>((c >>  8) & 0xFF),
                        static_cast<uint8_t>( c        & 0xFF), 255};
            }
        } catch (...) {}
    }

    // rgb(r,g,b)
    if (s.rfind("rgb(", 0) == 0) {
        int rv = 0, gv = 0, bv = 0;
        if (std::sscanf(s.c_str(), "rgb(%d,%d,%d)", &rv, &gv, &bv) == 3)
            return {static_cast<uint8_t>(rv),
                    static_cast<uint8_t>(gv),
                    static_cast<uint8_t>(bv), 255};
    }

    return {0, 0, 0, 255}; // 未知颜色 -> 黑色
}