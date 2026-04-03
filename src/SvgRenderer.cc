#include "SvgRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <d3dcompiler.h>
#include <fstream>
#include <iterator>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#include <iostream>

using namespace tjsvg;
using namespace DirectX;
using Microsoft::WRL::ComPtr;

SvgRenderer::SvgRenderer(HWND hwnd) {
    initD3D(hwnd);
    initPipeline();
}

SvgRenderer::~SvgRenderer() {}

void SvgRenderer::initD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;

    D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                  D3D11_SDK_VERSION, &sd, &m_swapChain, &m_device, nullptr,
                                  &m_context);

    ComPtr<ID3D11Texture2D> backBuffer;
    m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_renderTargetView);
}

void SvgRenderer::initPipeline() {
    // 编译着色器 (实际开发中建议从文件加载)
    ComPtr<ID3DBlob> vsBlob, psBlob;
    // 这里假设 shaders.hlsl 已存在
    D3DCompileFromFile(L"./assets/shaders/shaders.hlsl", nullptr, nullptr, "VS", "vs_4_0", 0, 0,
                       &vsBlob, nullptr);
    D3DCompileFromFile(L"./assets/shaders/shaders.hlsl", nullptr, nullptr, "PS", "ps_4_0", 0, 0,
                       &psBlob, nullptr);

    m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr,
                                 &m_vertexShader);
    m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr,
                                &m_pixelShader);

    // 定义单位矩形的顶点 (0,0 到 1,1)
    float vertices[] = {0, 0, 1, 0, 0, 1, 1, 1};
    D3D11_BUFFER_DESC bd = {sizeof(vertices), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER};
    D3D11_SUBRESOURCE_DATA sd = {vertices};
    m_device->CreateBuffer(&bd, &sd, &m_vertexBuffer);

    // 常量缓冲区
    D3D11_BUFFER_DESC cbd = {sizeof(ConstantBufferData), D3D11_USAGE_DEFAULT,
                             D3D11_BIND_CONSTANT_BUFFER};
    m_device->CreateBuffer(&cbd, nullptr, &m_constantBuffer);

    // 输入布局
    // 这部分你已经是正确的，无需改动
    D3D11_INPUT_ELEMENT_DESC ied[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}};

    m_device->CreateInputLayout(ied, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(),
                                &m_inputLayout);
}

bool SvgRenderer::loadFromFile(const std::string &filepath) {
    std::ifstream file(filepath);
    if (!file.is_open())
        return false;
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    try {
        m_shapes.clear();
        SvgLexer lexer(content);
        SvgParser parser(lexer.tokenize());
        processNode(parser.parse());
    } catch (...) {
        return false;
    }
    return true;
}

void SvgRenderer::processNode(std::shared_ptr<SvgElement> node) {
    if (!node)
        return;
    auto &attrs = node->attributes;
    auto getF = [&](const std::string &k) {
        return attrs.count(k) ? std::stof(attrs.at(k)) : 0.0f;
    };

    if (node->tagName == "rect") {
        m_shapes.push_back({Shape::Rect,
                            {getF("x"), getF("y")},
                            {getF("width"), getF("height")},
                            parseColorToVec4(attrs.count("fill") ? attrs.at("fill") : "black")});
    } else if (node->tagName == "circle") {
        float r = getF("r");
        m_shapes.push_back({Shape::Circle,
                            {getF("cx") - r, getF("cy") - r},
                            {r * 2, r * 2},
                            parseColorToVec4(attrs.count("fill") ? attrs.at("fill") : "black")});
    }

    for (auto &child : node->children)
        processNode(child);
}

void SvgRenderer::render(int width, int height) {
    if (!m_renderTargetView)
        return;

    // 1. 清屏 (白色)
    float clearColor[] = {0.0f, 0.0f, 0.0f, 0.0f};
    m_context->ClearRenderTargetView(m_renderTargetView.Get(), clearColor);

    // 2. 设置视口
    D3D11_VIEWPORT vp = {0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f};
    m_context->RSSetViewports(1, &vp);
    m_context->OMSetRenderTargets(1, m_renderTargetView.GetAddressOf(), nullptr);

    // 3. 配置管线状态
    UINT stride = sizeof(float) * 2; // x, y
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetInputLayout(m_inputLayout.Get());
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);

    // 4. 遍历并绘制
    for (const auto &shape : m_shapes) {
        // 更新 GPU 缓冲区数据
        ConstantBufferData cb;
        cb.color = shape.color;
        cb.screenRes = {(float)width, (float)height};
        cb.isCircle = (shape.type == Shape::Circle) ? 1.0f : 0.0f;
        cb.padding = 0.0f;
        cb.rectPos = shape.position; // 补上这两行
        cb.rectSize = shape.size;

        // 我们需要把 shape.position 和 shape.size 也传给着色器
        // 建议在 ConstantBufferData 结构体里增加这两个字段并在 shaders.hlsl 中接收
        m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);

        m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
        m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

        m_context->Draw(4, 0); // 绘制单位矩形，着色器负责缩放和偏移
    }

    // 5. 交换缓冲区（呈现图像）
    m_swapChain->Present(1, 0);
}

XMFLOAT4 SvgRenderer::parseColorToVec4(std::string s) {
    if (s == "red")
        return {1, 0, 0, 1};
    if (s == "blue")
        return {0, 0, 1, 1};
    // ... 保持之前的十六进制逻辑，只需除以 255.0f ...
    return {0, 0, 0, 1};
}