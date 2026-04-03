#include "SvgRenderer.hpp"
#include "SvgSoftwareRenderer.hpp"
#include <windows.h>

using namespace tjsvg;

// 全局渲染器指针
SvgRenderer* g_renderer = nullptr;
SvgSoftwareRenderer* g_soft_render = nullptr;

// 切换开关：true 使用软件渲染，false 使用 D3D11 渲染
bool g_use_software_rendering = true;

// 窗口过程回调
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
            // --- 软件渲染分支 ---
            g_soft_render->render(w, h);
            const uint8_t* pixels = g_soft_render->getFrameBuffer();

            BITMAPINFO bmi = {};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h; // 负数表示 Top-Down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            // 将内存中的像素阵列拷贝到屏幕设备上下文
            StretchDIBits(hdc, 0, 0, w, h, 0, 0, w, h, pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
        else if (g_renderer) {
            // --- GPU 渲染分支 ---
            g_renderer->render(w, h);
        }

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE: {
        // 可以在这里触发重绘
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_KEYDOWN: {
        // 按下空白键切换渲染模式，方便对比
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

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR lpCmdLine, _In_ int nCmdShow) {

    // 1. 注册窗口类
    const wchar_t CLASS_NAME[] = L"SvgWindow";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    // 2. 创建窗口
    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, 
        L"TJSVG - Software Renderer (Press Space to Switch)",
        WS_OVERLAPPEDWINDOW, 
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, 
        NULL, NULL, hInstance, NULL
    );

    if (hwnd == NULL) return 0;

    // 3. 初始化渲染器
    g_renderer = new SvgRenderer(hwnd);
    g_soft_render = new SvgSoftwareRenderer();

    // 4. 加载并解析 SVG (两个渲染器都加载)
    const std::string svgPath = "./assets/test-path.svg";
    bool load1 = g_renderer->loadFromFile(svgPath);
    bool load2 = g_soft_render->loadFromFile(svgPath);

    if (!load1 || !load2) {
        OutputDebugStringA("Warning: Failed to load SVG file.\n");
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    // 5. 消息循环
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 6. 清理资源
    if (g_renderer) {
        delete g_renderer;
        g_renderer = nullptr;
    }
    if (g_soft_render) {
        delete g_soft_render;
        g_soft_render = nullptr;
    }

    return (int)msg.wParam;
}

int main() {
    return wWinMain(GetModuleHandle(NULL), NULL, GetCommandLineW(), SW_SHOWNORMAL);
}