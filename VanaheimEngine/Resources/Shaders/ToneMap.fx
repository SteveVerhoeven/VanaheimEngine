Texture2D<float4> gScene : register(t0);
Texture2D<uint> gObjectIds : register(t1);
uint gSelected=0;
float gExposure = 1.0f;
float3 gSkyHorizon = float3(0.35f, 0.40f, 0.45f);
float3 gSkyZenith = float3(0.13f, 0.20f, 0.28f);

float4 VS(uint id : SV_VertexID) : SV_POSITION
{
    // One oversized triangle: no vertex buffer, no diagonal seam.
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
}

float4x4 gViewInverse;
bool gOrthographic=false;
float4 gOptics; // inverse focal lengths or ortho half extents, ambient occlusion, bloom
float4 gSun;
float4 gGrade;  // saturation, contrast, clouds, edge smoothing

float Hash(float2 q)
{
    float3 t=frac(q.xyx*float3(.1031,.1030,.0973));
    t+=dot(t,t.yzx+33.33);
    return frac((t.x+t.y)*t.z);
}
float CloudNoise(float2 p)
{
    float2 q=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(Hash(q),Hash(q+float2(1,0)),f.x),
                lerp(Hash(q+float2(0,1)),Hash(q+1),f.x),f.y);
}
float3 Sky(float3 view)
{
    float3 ray=normalize(mul(view,(float3x3)gViewInverse));
    float3 sun=gSun.xyz*rsqrt(max(.00001,dot(gSun.xyz,gSun.xyz)));
    float altitude=saturate(ray.y);
    float3 color=lerp(gSkyHorizon,gSkyZenith,smoothstep(0,.52,altitude));
    float2 p=ray.xz*float2(1.7,3.8)/(altitude+.085);
    float cloud=CloudNoise(p)*.52+CloudNoise(p*2.15)*.27+
                CloudNoise(p*4.83)*.14+CloudNoise(p*9.5)*.07;
    float cover=smoothstep(.35,.76,cloud)*gGrade.z*smoothstep(.01,.19,altitude);
    float alignment=saturate(dot(ray,sun));
    color=lerp(color,gSkyHorizon*(1.15+.6*cloud),cover);
    float glow=pow(alignment,24)*.24+smoothstep(.9996,.99993,alignment)*3;
    return color+float3(1,.66,.35)*glow*gSun.w*(1-cover);
}
float3 Ray(float2 pixel,float2 reciprocal)
{
    return float3((pixel*reciprocal*2-1)*float2(1,-1)*gOptics.xy,1);
}
// In an orthographic view the pixel changes the origin of the ray.
float3 ViewPosition(float3 view,float depth)
{
    return gOrthographic ? float3(view.xy,depth) : view*depth;
}
float3 PositionAt(float2 pixel,float2 reciprocal)
{
    float depth=gScene.Load(int3(floor(pixel),0)).a-1;
    return ViewPosition(Ray(floor(pixel)+.5,reciprocal),max(depth,0));
}
float3 Shorter(float3 a,float3 b)
{
    return abs(a.z)<abs(b.z)?a:b;
}
float Occlusion(float2 pixel,float2 reciprocal,float3 pos)
{
    if(gOptics.z<=0 || pos.z<.05 || pos.z>90) return 1;
    float3 dx=Shorter(PositionAt(pixel+float2(1,0),reciprocal)-pos,pos-PositionAt(pixel-float2(1,0),reciprocal));
    float3 dy=Shorter(PositionAt(pixel+float2(0,1),reciprocal)-pos,pos-PositionAt(pixel-float2(0,1),reciprocal));
    float3 n=cross(dx,dy);
    n*=rsqrt(max(dot(n,n),1e-14));
    float radius=clamp(.45/((gOrthographic?1.0:pos.z)*gOptics.y*reciprocal.y),3,38);
    float sum=0;
    [unroll] for(int i=0;i<12;++i)
    {
        float a=float(i)*2.399963;
        float2 dv=float2(cos(a),sin(a))*(radius*(i+1)/12+1);
        float3 target=PositionAt(pixel+dv,reciprocal);
        float3 d=target-pos;
        float d2=max(dot(d,d),.00001);
        float horizon=saturate((dot(n,d)-.016)*rsqrt(d2)-.08);
        sum+=target.z>0?horizon*saturate(1-d2*.55):0;
    }
    return 1-min(sum*(gOptics.z*.28),.66);
}
float Luma(float3 c) { return dot(c,float3(.2126,.7152,.0722)); }
float3 FilterEdge(int2 p,float3 center)
{
    if (gGrade.w<=0) return center;
    float4 a=gScene.Load(int3(p+int2(-1,0),0));
    float4 b=gScene.Load(int3(p+int2(1,0),0));
    float4 c=gScene.Load(int3(p+int2(0,-1),0));
    float4 d=gScene.Load(int3(p+int2(0,1),0));
    // Out-of-range loads and clear sky have no geometry color.
    // Avoid black borders along the silhouette and viewport.
    if (a.a==0) a.rgb=center;
    if (b.a==0) b.rgb=center;
    if (c.a==0) c.rgb=center;
    if (d.a==0) d.rgb=center;
    float2 gradient=abs(float2(Luma(a.rgb-b.rgb),Luma(c.rgb-d.rgb)));
    float weight=smoothstep(.025,.20,max(gradient.x,gradient.y))*gGrade.w;
    float4 pair=gradient.x>gradient.y?a+b:c+d;
    return lerp(center,pair.rgb*.5,pair.a>0?.36*weight:0);
}
float4 PS(float4 position : SV_POSITION) : SV_TARGET
{
    float4 scene = gScene.Load(int3(position.xy, 0));
    uint width, height;
    gScene.GetDimensions(width, height);
    float2 reciprocal=1.0/float2(width,height);
    float3 view=Ray(position.xy,reciprocal);
    // Linear camera depth plus one in HDR alpha. Zero denotes clear sky.
    float3 hdr;
    if(scene.a==0) hdr=Sky(gOrthographic ? float3(0,0,1) : view);
    else
    {
        hdr=FilterEdge(int2(position.xy),scene.rgb);
        hdr*=Occlusion(position.xy,reciprocal,ViewPosition(view,scene.a-1));
    }
    float3 x=min(max(hdr*gExposure,0),10000);
    // Sample the highlights before compression. Normalize each ring separately.
    float3 glow = 0;
    [branch] if (gOptics.w>0)
    {
    [unroll] for(int i=0;i<8;++i)
    {
        float a = i * .78539816;
        float2 offset = float2(cos(a),sin(a))*float(height)/540;
        float3 nearColor = gScene.Load(int3(position.xy+offset*2.7,0)).rgb;
        float3 farColor = gScene.Load(int3(position.xy+offset*7,0)).rgb;
        glow += max(min(nearColor,8)-1,0) + .55*max(min(farColor,8)-1,0);
    }
    x += glow * (gOptics.w / 12.4) * gExposure;
    }
    float3 filmic = saturate((x * (2.51f*x + 0.03f)) / (x * (2.43f*x + 0.59f) + 0.14f));
    filmic=saturate((lerp(Luma(filmic).xxx,filmic,gGrade.x)-.18)*gGrade.y+.18);
    // The editor samples an ordinary UNORM target, so encode display sRGB here.
    float3 srgb = lerp(12.92f * filmic, 1.055f * pow(filmic, 1.0f/2.4f) - 0.055f, step(0.0031308f, filmic));
    [branch] if(gSelected!=0)
    {
        int2 p=int2(position.xy);
        bool inside=(gObjectIds.Load(int3(p,0))&gSelected)!=0;
        bool edge=false;
        [unroll] for(int i=1;i<=3;++i)
        {
            edge=edge || ((gObjectIds.Load(int3(p+int2(i,0),0))&gSelected)!=0)!=inside;
            edge=edge || ((gObjectIds.Load(int3(p-int2(i,0),0))&gSelected)!=0)!=inside;
            edge=edge || ((gObjectIds.Load(int3(p+int2(0,i),0))&gSelected)!=0)!=inside;
            edge=edge || ((gObjectIds.Load(int3(p-int2(0,i),0))&gSelected)!=0)!=inside;
        }
        srgb=lerp(srgb,float3(1,.63,.08),edge?.97:(inside?.13:0));
    }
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
