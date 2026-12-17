Texture2D<float4> gScene;
float gExposure = 1.0f;
float3 gSkyHorizon = float3(0.35f, 0.40f, 0.45f);
float3 gSkyZenith = float3(0.13f, 0.20f, 0.28f);

float4 VS(uint id : SV_VertexID) : SV_POSITION
{
    // One oversized triangle: no vertex buffer, no diagonal seam.
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
}

float4 PS(float4 position : SV_POSITION) : SV_TARGET
{
    float4 scene = gScene.Load(int3(position.xy, 0));
    uint width, height;
    gScene.GetDimensions(width, height);
    // The HDR clear has alpha zero; opaque scene pixels use alpha one.
    float skyGradient = smoothstep(0.0f, 0.58f, position.y / max(float(height), 1.0f));
    float3 sky = lerp(gSkyZenith, gSkyHorizon, skyGradient);
    float3 x = min(max(lerp(sky, scene.rgb, saturate(scene.a)) * gExposure, 0.0f), 10000.0f);
    // Sample the highlights before compression. Normalize each ring separately.
    float3 glow = 0;
    [unroll] for(int i=0;i<8;++i)
    {
        float a = i * .78539816;
        float2 offset = float2(cos(a),sin(a))*float(height)/540;
        float3 nearColor = gScene.Load(int3(position.xy+offset*2.7,0)).rgb;
        float3 farColor = gScene.Load(int3(position.xy+offset*7,0)).rgb;
        glow += max(min(nearColor,8)-1,0) + .55*max(min(farColor,8)-1,0);
    }
    x += glow * (.18 / 12.4) * gExposure;
    float3 filmic = saturate((x * (2.51f*x + 0.03f)) / (x * (2.43f*x + 0.59f) + 0.14f));
    // The editor samples an ordinary UNORM target, so encode display sRGB here.
    float3 srgb = lerp(12.92f * filmic, 1.055f * pow(filmic, 1.0f/2.4f) - 0.055f, step(0.0031308f, filmic));
    return float4(srgb, 1.0f);
}

DepthStencilState NoDepth { DepthEnable = FALSE; StencilEnable = FALSE; };
RasterizerState FullscreenRaster { CullMode = NONE; FillMode = SOLID; ScissorEnable = FALSE; };
BlendState Opaque { BlendEnable[0] = FALSE; RenderTargetWriteMask[0] = 0x0F; };
technique11 Composite
{
    pass P0
    {
        SetDepthStencilState(NoDepth, 0);
        SetRasterizerState(FullscreenRaster);
        SetBlendState(Opaque, float4(0,0,0,0), 0xffffffff);
        SetVertexShader(CompileShader(vs_5_0, VS()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS()));
    }
}
