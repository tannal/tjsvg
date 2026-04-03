#include "SvgRenderer.hpp"
#include "SvgSoftwareRenderer.hpp"
#include <windows.h>
#include <iostream>
#include <string>

using namespace tjsvg;

// 全局渲染器指针
SvgRenderer* g_renderer = nullptr;
SvgSoftwareRenderer* g_soft_render = nullptr;
bool g_use_software_rendering = true;

// 窗口过程回调 (保持不变)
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
            g_soft_render->render(w, h);
            const uint8_t* pixels = g_soft_render->getFrameBuffer();
            BITMAPINFO bmi = {};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            StretchDIBits(hdc, 0, 0, w, h, 0, 0, w, h, pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
        else if (g_renderer) {
            g_renderer->render(w, h);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE: {
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_KEYDOWN: {
        if (wParam == VK_SPACE) {
            g_use_software_rendering = !g_use_software_rendering;
            SetWindowTextW(hwnd, g_use_software_rendering ? L"TJSVG - Software Renderer" : L"TJSVG - GPU Renderer (D3D11)");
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

// 将核心逻辑封装，方便 main 调用
int RunApp(HINSTANCE hInstance, int nCmdShow, const std::string& svgPath) {
    const wchar_t CLASS_NAME[] = L"SvgWindow";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, 
        L"TJSVG - Software Renderer (Press Space to Switch)",
        WS_OVERLAPPEDWINDOW, 
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, 
        NULL, NULL, hInstance, NULL
    );

    if (hwnd == NULL) return 0;

    g_renderer = new SvgRenderer(hwnd);
    g_soft_render = new SvgSoftwareRenderer();

    // 尝试加载指定的路径
    bool load1 = g_renderer->loadFromFile(svgPath);
    bool load2 = g_soft_render->loadFromFile(svgPath);

    if (!load1 || !load2) {
        std::string warn = "Warning: Failed to load " + svgPath + "\n";
        OutputDebugStringA(warn.c_str());
        // 可以在这里弹窗提示用户
        MessageBoxA(hwnd, ("Could not open: " + svgPath).c_str(), "SVG Load Error", MB_ICONWARNING);
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (g_renderer) { delete g_renderer; g_renderer = nullptr; }
    if (g_soft_render) { delete g_soft_render; g_soft_render = nullptr; }

    return (int)msg.wParam;
}

// 统一入口
int main(int argc, char* argv[]) {
    std::string path = "./assets/test4.svg"; // 默认路径

    // 如果命令行有参数（argv[1] 是第一个路径参数）
    if (argc > 1) {
        path = argv[1];
    }

    return RunApp(GetModuleHandle(NULL), SW_SHOWNORMAL, path);
}