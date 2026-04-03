#include "SvgRenderer.hpp"
#include "SvgSoftwareRenderer.hpp"
#include <windows.h>
#include <windowsx.h> // 必须包含，用于 GET_X_LPARAM 和 GET_Y_LPARAM
#include <iostream>
#include <string>

using namespace tjsvg;

// 全局渲染器指针
SvgRenderer* g_renderer = nullptr;
SvgSoftwareRenderer* g_soft_render = nullptr;
bool g_use_software_rendering = true;

// --- 交互状态变量 ---
float g_zoom = 1.0f;          // 缩放比例
float g_offsetX = 0.0f;       // X 轴偏移量
float g_offsetY = 0.0f;       // Y 轴偏移量

// 鼠标交互辅助
bool g_isDragging = false;
POINT g_lastMousePos;

// 更新窗口标题，显示当前状态
void UpdateTitle(HWND hwnd) {
    wchar_t buf[256];
    swprintf(buf, 256, L"TJSVG - %s | Zoom: %.2f | Offset: (%.0f, %.0f)", 
             g_use_software_rendering ? L"Software" : L"GPU", g_zoom, g_offsetX, g_offsetY);
    SetWindowTextW(hwnd, buf);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rect;
        GetClientRect(hwnd, &rect);
        int w = rect.right - rect.left;
        int h = rect.bottom - rect.top;

        if (g_use_software_rendering && g_soft_render) {
            // 1. 同步交互参数到软件渲染器
            // 假设你在 SvgSoftwareRenderer 中定义了 updateTransform 接口
            g_soft_render->updateTransform(g_zoom, 0.0f, g_offsetX, g_offsetY);
            
            // 2. 执行渲染
            g_soft_render->render(w, h);
            
            const uint8_t* pixels = g_soft_render->getFrameBuffer();
            BITMAPINFO bmi = {};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h; // Top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            
            StretchDIBits(hdc, 0, 0, w, h, 0, 0, w, h, pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
        else if (g_renderer) {
            // GPU 渲染器也应同步变换（此处视你 GPU 实现而定）
            g_renderer->render(w, h);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }

    // --- 处理缩放 ---
    case WM_MOUSEWHEEL: {
        float delta = GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 1.1f : 0.9f;
        g_zoom *= delta;
        
        UpdateTitle(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    // --- 处理平移 (按下左键) ---
    case WM_LBUTTONDOWN: {
        g_isDragging = true;
        g_lastMousePos.x = GET_X_LPARAM(lParam);
        g_lastMousePos.y = GET_Y_LPARAM(lParam);
        SetCapture(hwnd); // 捕获鼠标，即使移出窗口也能继续拖拽
        return 0;
    }

    case WM_LBUTTONUP: {
        g_isDragging = false;
        ReleaseCapture();
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (g_isDragging) {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);

            // 计算位移并累加到偏移量
            g_offsetX += (float)(x - g_lastMousePos.x);
            g_offsetY += (float)(y - g_lastMousePos.y);

            g_lastMousePos.x = x;
            g_lastMousePos.y = y;

            UpdateTitle(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_SIZE: {
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_KEYDOWN: {
        if (wParam == VK_SPACE) {
            g_use_software_rendering = !g_use_software_rendering;
            UpdateTitle(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        // 按 'R' 键重置视图
        if (wParam == 'R') {
            g_zoom = 1.0f;
            g_offsetX = 0.0f;
            g_offsetY = 0.0f;
            UpdateTitle(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int RunApp(HINSTANCE hInstance, int nCmdShow, const std::string& svgPath) {
    const wchar_t CLASS_NAME[] = L"SvgWindow";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_SIZEALL); // 使用移动光标增加交互感
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, 
        L"TJSVG - Pan & Zoom (Drag Left Mouse / Scroll Wheel)",
        WS_OVERLAPPEDWINDOW, 
        CW_USEDEFAULT, CW_USEDEFAULT, 1024, 768, 
        NULL, NULL, hInstance, NULL
    );

    if (hwnd == NULL) return 0;

    g_renderer = new SvgRenderer(hwnd);
    g_soft_render = new SvgSoftwareRenderer();

    if (!g_soft_render->loadFromFile(svgPath)) {
        MessageBoxA(hwnd, ("Failed to load: " + svgPath).c_str(), "Error", MB_ICONERROR);
    }

    UpdateTitle(hwnd);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    delete g_renderer;
    delete g_soft_render;

    return (int)msg.wParam;
}

int main(int argc, char* argv[]) {
    std::string path = "./assets/test4.svg";
    if (argc > 1) path = argv[1];
    return RunApp(GetModuleHandle(NULL), SW_SHOWNORMAL, path);
}