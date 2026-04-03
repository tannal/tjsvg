#include "SvgRenderer.hpp"
#include <windows.h>

// 全局渲染器指针
SvgRenderer *g_renderer = nullptr;

// 窗口过程回调
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_PAINT: {
        // D3D11 模式下虽然不通过 HDC 绘图，但仍需调用 BeginPaint/EndPaint
        // 以通知 Windows 该窗口区域已完成重绘，否则会陷入死循环。
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);

        if (g_renderer) {
            RECT rect;
            GetClientRect(hwnd, &rect);
            int width = rect.right - rect.left;
            int height = rect.bottom - rect.top;

            // 调用 GPU 渲染接口，注意：现在只需传入宽高
            g_renderer->render(width, height);
        }

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE: {
        // 窗口大小改变时，可以在这里处理 SwapChain 的 Resize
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

    // 1. 注册窗口类 (使用 Unicode 版本)
    const wchar_t CLASS_NAME[] = L"SvgWindow";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    // 2. 创建窗口
    // 注意：必须先拿到 HWND 才能初始化 Direct3D
    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"TJSVG - GPU Accelerated Renderer (D3D11)",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL,
                                NULL, hInstance, NULL);

    if (hwnd == NULL)
        return 0;

    // 3. 初始化 GPU 渲染器
    // 传入窗口句柄用于 D3D11 交换链绑定
    g_renderer = new SvgRenderer(hwnd);

    // 4. 加载并解析 SVG
    if (!g_renderer->loadFromFile("./assets/test.svg")) {
        // 如果文件加载失败，至少能看到一个白色的 D3D 窗口
        OutputDebugStringA("Warning: Failed to load ./assets/test.svg\n");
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

    return (int)msg.wParam;
}

// 如果你习惯用 int main() 也可以，但在 Windows 下推荐用 WinMain 避免弹出控制台
int main() {
    return wWinMain(GetModuleHandle(NULL), NULL, GetCommandLineW(), SW_SHOWNORMAL);
}