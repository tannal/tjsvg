#pragma once

#include <d3d11.h>
#include <directxmath.h>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <wrl/client.h>

namespace tjsvg {
struct SvgElement;
}

class SvgRenderer {
public:
    SvgRenderer(HWND hwnd);
    ~SvgRenderer();

    bool loadFromFile(const std::string &filepath);
    void render(int width, int height);

private:
    struct Shape {
        enum Type { Circle, Rect } type;
        DirectX::XMFLOAT2 position;
        DirectX::XMFLOAT2 size;
        DirectX::XMFLOAT4 color;
    };

    struct ConstantBufferData {
        DirectX::XMFLOAT4 color;
        DirectX::XMFLOAT2 screenRes;
        float isCircle;
        float padding;
        DirectX::XMFLOAT2 rectPos;  // 新增
        DirectX::XMFLOAT2 rectSize; // 新增
    };

    // D3D11 资源
    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_renderTargetView;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;

    std::vector<Shape> m_shapes;

    void initD3D(HWND hwnd);
    void initPipeline();
    void processNode(std::shared_ptr<tjsvg::SvgElement> node);
    DirectX::XMFLOAT4 parseColorToVec4(std::string colorStr);
};