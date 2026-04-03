#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>


namespace tjsvg {
struct SvgElement;

// 基础点结构
struct Point {
    float x, y;
};

// 像素颜色结构体 (RGBA 格式)
struct ColorRGBA {
    uint8_t r, g, b, a;
};

class SvgSoftwareRenderer {
public:
    SvgSoftwareRenderer();
    ~SvgSoftwareRenderer();

    // 解析与加载 SVG 文件
    bool loadFromFile(const std::string &filepath);

    struct Bounds {
        float minX, minY, maxX, maxY;
    };
    Bounds getContentBounds() const;

    /**
     * 更新视图变换参数
     */
    void updateTransform(float zoom, float rotate, float tx, float ty) {
        m_zoom = zoom;
        m_rotate = rotate;
        m_tx = tx;
        m_ty = ty;
    }

    // 执行光栅化：将形状根据当前变换矩阵绘制到内存缓冲区中
    void render(int width, int height);

    // 获取渲染后的像素数据 (BGRA 格式，直接对接 Windows GDI)
    const uint8_t *getFrameBuffer() const {
        return m_frameBuffer.data();
    }

private:
    enum class ShapeType { Rect, Circle, Path };
    enum class FillRule { NonZero, EvenOdd }; // 新增：填充规则

    struct Shape {
        ShapeType type;

        // 原始几何参数 (Model Space)
        float rectX, rectY, rectW, rectH;
        float cx, cy, r;

        /**
         * 路径顶点集合 (Model Space)
         */
        std::vector<Point> pathPoints;

        bool isClosed = false;
        FillRule fillRule = FillRule::EvenOdd; // 默认为 Even-Odd

        // 样式属性
        ColorRGBA fillColor;
        ColorRGBA strokeColor;
        float strokeWidth = 0.0f;
        bool hasFill = true;
        bool hasStroke = false;
    };

    // --- 扫描线算法辅助结构 ---
    struct Edge {
        float yMin, yMax;
        float xAtYMin;
        float slopeInv; // dx/dy

        // 用于初始排序
        bool operator<(const Edge &other) const {
            if (yMin != other.yMin)
                return yMin < other.yMin;
            return xAtYMin < other.xAtYMin;
        }
    };

    // --- 核心成员变量 ---
    std::vector<Shape> m_shapes;
    std::vector<uint8_t> m_frameBuffer;
    int m_width = 0;
    int m_height = 0;

    // --- 变换矩阵参数 ---
    float m_zoom = 1.0f;
    float m_rotate = 0.0f;
    float m_tx = 0.0f;
    float m_ty = 0.0f;

    // --- 内部处理逻辑 ---
    void processNode(std::shared_ptr<SvgElement> node);
    void parsePath(const std::string &d, Shape &baseShape);

    // 将原始点 P 转换到屏幕坐标系 (应用 zoom, rotate, tx, ty)
    Point transformPoint(Point p) const;

    ColorRGBA parseColor(std::string colorStr, bool *outHasColor = nullptr);

    // --- 核心光栅化函数 ---
    void clear(ColorRGBA color);

    void drawRect(const Shape &rect);
    void drawCircle(const Shape &circle);

    // 路径绘制逻辑
    void drawPath(const Shape &path);
    // Even-Odd 扫描线填充实现
    void fillPathEvenOdd(const std::vector<Point> &screenPoints, ColorRGBA color);
    // 描边实现
    void strokePath(const std::vector<Point> &screenPoints, ColorRGBA color, float width,
                    bool closed);

    // 带 Alpha 混合的像素设置
    void setPixel(int x, int y, ColorRGBA color);

    // --- 几何与曲线辅助函数 ---
    float pointToLineDist(Point p, Point a, Point b);

    void sampleQuadraticBezier(Point p0, Point p1, Point p2, std::vector<Point> &outPoints,
                               int segments = 20);

    void sampleCubicBezier(Point p0, Point p1, Point p2, Point p3, std::vector<Point> &outPoints,
                           int segments = 25);
    void sampleArc(Point p0,               // 起点
                   float rx, float ry,     // 椭圆半径
                   float xAxisRotationDeg, // x 轴旋转角（度）
                   bool largeArc, bool sweep,
                   Point p1, // 终点
                   std::vector<Point> &out, int segmentsPerQuarter);
};
} // namespace tjsvg