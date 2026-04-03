cbuffer ConstantBuffer : register(b0) {
    float4 uColor;      // 16 bytes (offset 0)
    float2 uScreenRes;  // 8 bytes  (offset 16)
    float  uIsCircle;   // 4 bytes  (offset 24)
    float  uPadding;    // 4 bytes  (offset 28) - 凑满 32 字节
    float2 uRectPos;    // 8 bytes  (offset 32)
    float2 uRectSize;   // 8 bytes  (offset 40) - 总计 48 字节 (16的倍数)
};

struct VS_INPUT {
    float2 pos : POSITION; // 传入的单位矩形顶点 (0,0), (1,0), (0,1), (1,1)
};

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD;
};

PS_INPUT VS(VS_INPUT input) {
    PS_INPUT output;
    
    // 使用 Constant Buffer 中的位置和尺寸进行变换
    float2 pixelPos = uRectPos + input.pos * uRectSize;
    
    // 映射到 NDC 空间: [0, ScreenWidth] -> [-1, 1], 翻转 Y 轴
    float2 ndc = (pixelPos / uScreenRes) * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f);
    
    output.pos = float4(ndc, 0.0f, 1.0f);
    output.uv  = input.pos; // 将单位坐标作为 UV 传给像素着色器
    return output;
}

float4 PS(PS_INPUT input) : SV_Target {
    if (uIsCircle > 0.5f) {
        // 计算当前像素到单位矩形中心 (0.5, 0.5) 的距离
        float dist = distance(input.uv, float2(0.5f, 0.5f));
        
        // 使用 smoothstep 实现丝滑的抗锯齿边缘 (半径 0.5)
        float alpha = 1.0f - smoothstep(0.48f, 0.5f, dist);
        
        // 如果完全透明则丢弃像素，优化性能并避免覆盖背景
        if (alpha <= 0.0f) discard;
        
        return float4(uColor.rgb, uColor.a * alpha);
    }
    
    // 矩形直接返回颜色
    return uColor;
}