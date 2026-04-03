#pragma once

#include <vector>
#include <string>
#include <memory>
#include <cstdint>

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
        bool loadFromFile(const std::string& filepath);

        // 执行光栅化：将形状绘制到内存缓冲区中
        void render(int width, int height);

        // 获取渲染后的像素数据 (BGRA 格式，直接对接 Windows GDI)
        const uint8_t* getFrameBuffer() const { return m_frameBuffer.data(); }

    private:
        enum class ShapeType { Rect, Circle, Path };

        struct Shape {
            ShapeType type;
            
            // 几何属性
            float x, y, w, h;       // 包含描边的完整遍历包围盒
            float rectX, rectY, rectW, rectH; // 原始矩形参数
            float cx, cy, r;        // 圆形专用参数
            std::vector<Point> pathPoints; // 路径顶点
            
            // 路径状态
            // 重要：用于区分路径是否由 'Z' 或 'z' 指令闭合
            // 如果为 false，描边将不会连接最后一个点和第一个点
            bool isClosed = false; 

            // 样式属性
            ColorRGBA fillColor;
            ColorRGBA strokeColor;
            float strokeWidth = 0.0f;
            bool hasFill = true;
            bool hasStroke = false;
        };

        std::vector<Shape> m_shapes;
        std::vector<uint8_t> m_frameBuffer;
        int m_width = 0;
        int m_height = 0;

        // --- 内部处理逻辑 ---
        void processNode(std::shared_ptr<SvgElement> node);
        
        // 解析颜色，若为 "none" 则返回透明并将 outHasColor 设为 false
        ColorRGBA parseColor(std::string colorStr, bool* outHasColor = nullptr);

        // --- 核心光栅化函数 ---
        void clear(ColorRGBA color);
        
        // 绘制矩形（包含填充与描边）
        void drawRect(const Shape& rect);
        
        // 绘制圆形（包含填充与描边）
        void drawCircle(const Shape& circle);
        
        // 绘制路径（扫描线填充 + 线段距离描边）
        void drawPath(const Shape& path);
        
        // 设置像素点 (内部自动处理 BGRA 转换)
        void setPixel(int x, int y, ColorRGBA color);

        // --- 几何辅助函数 ---
        
        /**
         * 计算点 P 到线段 AB 的最短距离
         * 用于计算路径和矩形的描边区域
         */
        float pointToLineDist(Point p, Point a, Point b);
    };
}