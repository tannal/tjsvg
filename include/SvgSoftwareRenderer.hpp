#pragma once

#include <vector>
#include <string>
#include <memory>
#include <cstdint>

namespace tjsvg {
    struct SvgElement;

    // 像素颜色结构体 (RGBA 格式)
    struct ColorRGBA {
        uint8_t r, g, b, a;
    };

    class SvgSoftwareRenderer {
    public:
        SvgSoftwareRenderer();
        ~SvgSoftwareRenderer();

        // 解析与加载
        bool loadFromFile(const std::string& filepath);

        // 执行光栅化：将形状绘制到内存缓冲区中
        void render(int width, int height);

        // 获取渲染后的像素数据 (用于显示)
        const uint8_t* getFrameBuffer() const { return m_frameBuffer.data(); }

    private:
        enum class ShapeType { Rect, Circle };

        struct Shape {
            ShapeType type;
            float x, y, w, h; // 边界框
            float cx, cy, r;  // 圆形专用参数
            ColorRGBA color;
        };

        std::vector<Shape> m_shapes;
        std::vector<uint8_t> m_frameBuffer;
        int m_width = 0;
        int m_height = 0;

        // 内部处理逻辑
        void processNode(std::shared_ptr<SvgElement> node);
        ColorRGBA parseColor(std::string colorStr);

        // 手搓光栅化核心函数
        void clear(ColorRGBA color);
        void drawRect(const Shape& rect);
        void drawCircle(const Shape& circle);
        
        // 像素读写点
        void setPixel(int x, int y, ColorRGBA color);
    };
}