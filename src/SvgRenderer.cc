#include "SvgRenderer.hpp"
#include "SvgLexer.hpp"
#include "SvgParser.hpp"
#include <d3dcompiler.h>
#include <fstream>
#include <iterator>
#include <iostream>
#include <algorithm>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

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

    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                  D3D11_SDK_VERSION, &sd, &m_swapChain, &m_device, nullptr,
                                  &m_context);
    
    if (FAILED(hr)) return;

    ComPtr<ID3D11Texture2D> backBuffer;
    m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_renderTargetView);
}

void SvgRenderer::initPipeline() {
    ComPtr<ID3DBlob> vsBlob, psBlob, errorBlob;
    
    // 编译顶点着色器
    HRESULT hr = D3DCompileFromFile(L"./assets/shaders/shaders.hlsl", nullptr, nullptr, "VS", "vs_4_0", 0, 0, &vsBlob, &errorBlob);
    if (FAILED(hr)) {
        if (errorBlob) OutputDebugStringA((char*)errorBlob->GetBufferPointer());
        return;
    }

    // 编译像素着色器
    hr = D3DCompileFromFile(L"./assets/shaders/shaders.hlsl", nullptr, nullptr, "PS", "ps_4_0", 0, 0, &psBlob, &errorBlob);
    if (FAILED(hr)) {
        if (errorBlob) OutputDebugStringA((char*)errorBlob->GetBufferPointer());
        return;
    }

    m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader);
    m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_pixelShader);

    // 定义单位矩形的顶点 (Triangle Strip 顺序: 左上, 右上, 左下, 右下)
    float vertices[] = {
        0.0f, 0.0f, 
        1.0f, 0.0f, 
        0.0f, 1.0f, 
        1.0f, 1.0f
    };

    D3D11_BUFFER_DESC bd = {sizeof(vertices), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER};
    D3D11_SUBRESOURCE_DATA sd = {vertices};
    m_device->CreateBuffer(&bd, &sd, &m_vertexBuffer);

    // 常量缓冲区定义
    D3D11_BUFFER_DESC cbd = {sizeof(ConstantBufferData), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER};
    m_device->CreateBuffer(&cbd, nullptr, &m_constantBuffer);

    // 输入布局
    D3D11_INPUT_ELEMENT_DESC ied[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };

    m_device->CreateInputLayout(ied, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout);
}

bool SvgRenderer::loadFromFile(const std::string &filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) return false;
    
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
    if (!node) return;
    auto &attrs = node->attributes;
    auto getF = [&](const std::string &k) {
        return attrs.count(k) ? std::stof(attrs.at(k)) : 0.0f;
    };

    if (node->tagName == "rect") {
        m_shapes.push_back({
            Shape::Rect,
            {getF("x"), getF("y")},
            {getF("width"), getF("height")},
            parseColorToVec4(attrs.count("fill") ? attrs.at("fill") : "black")
        });
    } else if (node->tagName == "circle") {
        float r = getF("r");
        m_shapes.push_back({
            Shape::Circle,
            {getF("cx") - r, getF("cy") - r},
            {r * 2, r * 2},
            parseColorToVec4(attrs.count("fill") ? attrs.at("fill") : "black")
        });
    }

    for (auto &child : node->children)
        processNode(child);
}

void SvgRenderer::render(int width, int height) {
    if (!m_renderTargetView || m_shapes.empty()) return;

    // 1. 清屏 (背景设置为白色)
    float clearColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    m_context->ClearRenderTargetView(m_renderTargetView.Get(), clearColor);

    // 2. 设置视口
    D3D11_VIEWPORT vp = {0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f};
    m_context->RSSetViewports(1, &vp);
    m_context->OMSetRenderTargets(1, m_renderTargetView.GetAddressOf(), nullptr);

    // 3. 配置管线状态
    UINT stride = sizeof(float) * 2;
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetInputLayout(m_inputLayout.Get());
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);

    // 4. 遍历并绘制
    for (const auto &shape : m_shapes) {
        ConstantBufferData cb;
        cb.color = shape.color;
        cb.screenRes = {(float)width, (float)height};
        cb.isCircle = (shape.type == Shape::Circle) ? 1.0f : 0.0f;
        cb.padding = 0.0f;
        cb.rectPos = shape.position;
        cb.rectSize = shape.size;

        // 更新常量缓冲区
        m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
        m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
        m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

        m_context->Draw(4, 0);
    }

    // 5. 呈现
    m_swapChain->Present(1, 0);
}

XMFLOAT4 SvgRenderer::parseColorToVec4(std::string s) {
    // 转换为小写以便匹配
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);

    if (s == "red")   return {1.0f, 0.0f, 0.0f, 1.0f};
    if (s == "blue")  return {0.0f, 0.0f, 1.0f, 1.0f};
    if (s == "green") return {0.0f, 0.5f, 0.0f, 1.0f};
    if (s == "white") return {1.0f, 1.0f, 1.0f, 1.0f};
    if (s == "black" || s == "none") return {0.0f, 0.0f, 0.0f, 1.0f};

    // 解析十六进制颜色 #RRGGBB
    if (s[0] == '#' && s.length() == 7) {
        try {
            int r = std::stoi(s.substr(1, 2), nullptr, 16);
            int g = std::stoi(s.substr(3, 2), nullptr, 16);
            int b = std::stoi(s.substr(5, 2), nullptr, 16);
            return {(float)r / 255.0f, (float)g / 255.0f, (float)b / 255.0f, 1.0f};
        } catch (...) {
            return {0, 0, 0, 1};
        }
    }

    return {0.0f, 0.0f, 0.0f, 1.0f}; // 默认黑色
}