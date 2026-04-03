cbuffer ConstantBuffer : register(b0) {
    float4 uColor;
    float2 uScreenRes;
    float  uIsCircle;
    float  uPadding;
    float2 uRectPos;   // 移到这里
    float2 uRectSize;
};

struct VS_INPUT {
    float2 pos : POSITION;  // 只需要单位坐标
};

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD;
};

PS_INPUT VS(VS_INPUT input) {
    PS_INPUT output;
    float2 pixelPos = uRectPos + input.pos * uRectSize;  // 用常量缓冲区的值
    float2 ndc = (pixelPos / uScreenRes) * float2(2, -2) + float2(-1, 1);
    output.pos = float4(ndc, 0, 1);
    output.uv  = input.pos;
    return output;
}

float4 PS(PS_INPUT input) : SV_Target {
    if (uIsCircle > 0.5) {
        float dist  = distance(input.uv, float2(0.5, 0.5));
        float alpha = 1.0 - smoothstep(0.48, 0.5, dist);
        if (alpha <= 0.0) discard;
        return float4(uColor.rgb, uColor.a * alpha);
    }
    return uColor;
}