#include "SvgRenderer.hpp"
#include <windows.h>
using namespace tjsvg;
SvgRenderer *g_renderer = nullptr;

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (g_renderer) {
            // --- 修改这里 ---
            RECT rect;
            GetClientRect(hwnd, &rect); // 获取当前窗口的实际宽高
            int width = rect.right - rect.left;
            int height = rect.bottom - rect.top;

            g_renderer->render(hdc, width, height);
            // ----------------
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int main() {
    // 1. 初始化渲染器并添加图形
    g_renderer = new SvgRenderer();

    if (!g_renderer->loadFromFile("./assets/test.svg")) {
        MessageBoxA(NULL, "Failed to load SVG", "Error", MB_OK);
    }

    // ... 注册窗口、创建窗口、消息循环代码同上 ...

    // 2. 注册窗口类
    const wchar_t CLASS_NAME[] = L"SvgWindow";
    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    RegisterClass(&wc);

    // 3. 创建窗口
    HWND hwnd = CreateWindowEx(0, CLASS_NAME, L"C++ SVG Renderer (GDI+)", WS_OVERLAPPEDWINDOW,
                               CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL,
                               GetModuleHandle(NULL), NULL);

    if (hwnd == NULL)
        return 0;

    ShowWindow(hwnd, SW_SHOW);

    // 4. 消息循环
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    delete g_renderer;
    return 0;
}