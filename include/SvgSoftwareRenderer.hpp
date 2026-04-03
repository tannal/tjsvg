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

        /**
         * 更新视图变换参数
         * @param zoom    缩放比例 (1.0 为原始大小)
         * @param rotate  旋转弧度
         * @param tx      水平平移像素
         * @param ty      垂直平移像素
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
        const uint8_t* getFrameBuffer() const { return m_frameBuffer.data(); }

    private:
        enum class ShapeType { Rect, Circle, Path };

        struct Shape {
            ShapeType type;
            
            // 几何属性 (Screen Space - 变换后的包围盒)
            float x, y, w, h;   
            
            // 原始几何参数 (Model Space)
            float rectX, rectY, rectW, rectH; 
            float cx, cy, r;        
            
            /**
             * 路径顶点集合 (Model Space)
             * 存储原始 SVG 坐标，在 render 时再实时转换
             */
            std::vector<Point> pathPoints; 
            
            bool isClosed = false; 

            // 样式属性
            ColorRGBA fillColor;
            ColorRGBA strokeColor;
            float strokeWidth = 0.0f;
            bool hasFill = true;
            bool hasStroke = false;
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
        
        // 将原始点 P 转换到屏幕坐标系
        Point transformPoint(Point p) const;

        ColorRGBA parseColor(std::string colorStr, bool* outHasColor = nullptr);

        // --- 核心光栅化函数 ---
        void clear(ColorRGBA color);
        
        // 渲染函数现在需要内部处理 transformPoint
        void drawRect(const Shape& rect);
        void drawCircle(const Shape& circle);
        void drawPath(const Shape& path);
        
        void setPixel(int x, int y, ColorRGBA color);

        // --- 几何与曲线辅助函数 ---
        float pointToLineDist(Point p, Point a, Point b);

        void sampleQuadraticBezier(Point p0, Point p1, Point p2, 
                                   std::vector<Point>& outPoints, int segments = 20);

        void sampleCubicBezier(Point p0, Point p1, Point p2, Point p3, 
                               std::vector<Point>& outPoints, int segments = 25);
    };
}