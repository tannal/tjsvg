#pragma once

#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <memory>
#include <map>

namespace tjsvg {


// 向前声明，避免头文件循环引用
struct SvgElement;

class SvgRenderer {
public:
    SvgRenderer();
    ~SvgRenderer();

    /**
     * @brief 从文件加载 SVG 并触发解析流程
     * 流程：File -> Lexer (Tokens) -> Parser (DOM Tree) -> Renderer (Shapes)
     */
    bool loadFromFile(const std::string& filepath);
    
    /**
     * @brief 在指定的设备上下文 (HDC) 上渲染所有解析出的形状
     */
    void render(HDC hdc, int width, int height);

private:
    // 渲染器内部使用的轻量级形状表示
    struct Shape {
        enum Type { Circle, Rect } type;
        Gdiplus::RectF bounds;
        Gdiplus::Color color;
    };

    std::vector<Shape> m_shapes;
    ULONG_PTR m_gdiplusToken;

    /**
     * @brief 递归处理解析出的 SvgElement 树
     */
    void processNode(std::shared_ptr<SvgElement> node);

    /**
     * @brief 将字符串格式的颜色（如 "red" 或 "#FF0000"）转换为 Gdiplus::Color
     */
    Gdiplus::Color parseColor(std::string colorStr);
};
}