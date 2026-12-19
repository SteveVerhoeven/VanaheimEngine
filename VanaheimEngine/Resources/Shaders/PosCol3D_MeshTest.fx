float4x4 gWorldViewProj : WorldViewProjection;
float4x4 gWorldInverseTranspose;
float4x4 gWorld;
float3 gCameraPosition;
float gRoughness = 0.65f;
float gMetallic = 0.0f;
float gEmission = 0;
float gWeathering = 0;
float gOpacity = 1;
TextureCube gEnvironment;
float gEnvironmentStrength = 0;
float gSkyFill = 0;
SamplerState gProbeSampler
{
    Filter = MIN_MAG_MIP_LINEAR;
    AddressU = Clamp;
    AddressV = Clamp;
    AddressW = Clamp;
};

// Ordered coverage keeps HDR alpha available for linear depth in both views.
void Coverage(float2 pixel)
{
    if (gOpacity >= 1) return;
    uint2 q = uint2(pixel) & 3u;
    uint2 bits = (q.xx ^ q.yy);
    uint rank = ((bits.x & 1u)<<3) | ((q.y & 1u)<<2) | (bits.x & 2u) | ((q.y & 2u)>>1);
    clip(gOpacity - (float(rank)+.5)/16);
}
bool gUseConcrete = false;
float3 gSunDirection = float3(-0.45f, 0.8f, -0.35f);
float3 gSunColor = float3(1.0f, 0.96f, 0.88f);
float gSunIntensity = 2.5f;
float gExposure = 1.0f;
Texture2D gShadowMap;
float4x4 gLightViewProjection;
bool gUseShadowMap = false;
float2 gShadowTexelSize = float2(0.0009765625f, 0.0009765625f);
float gShadowBias = 0.001f;
SamplerComparisonState gShadowSampler
{
	Filter = COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	AddressU = Border;
	AddressV = Border;
	BorderColor = float4(1,1,1,1);
	ComparisonFunc = LESS_EQUAL;
};
float gFogDensity = 0.0f;
float3 gFogColor = float3(0.35f, 0.40f, 0.45f);
float3 gAmbientColor = float3(0.15f, 0.15f, 0.15f);
Texture2D gBaseColorMap;
Texture2D gNormalMap;
bool gUseNormalMap = false;
Texture2D gMetallicRoughnessMap;
bool gUseBaseColorMap = false;
bool gUseMetallicRoughnessMap = false;
SamplerState gSamplerState { Filter = ANISOTROPIC; MaxAnisotropy = 8; AddressU = Wrap; AddressV = Wrap; };

// ------------------------
// Input/Output structs
// ------------------------
struct VS_INPUT
{
	float3 Position : POSITION;
	float2 UV : TEXCOORD0;
	float3 Color : COLOR;
	float3 Normal : NORMAL;
};
struct VS_OUTPUT
{
	float3 WorldPosition : TEXCOORD0;
	float2 UV : TEXCOORD1;
	float4 Position : SV_POSITION;			// SV = system variable
	float3 Color : COLOR;
	float3 Normal : NORMAL;
};

// ------------------------
// Vertex shader
// ------------------------
bool gScatterEnabled = false;
float4 gScatter[64];
bool gWater = false;
bool gTerrain = false;
float gWaveTime = 0;
float3 InstancePosition(float3 p,uint id)
{
    if(gScatterEnabled) p=p*gScatter[id].w+gScatter[id].xyz;
    return p;
}
VS_OUTPUT VS(VS_INPUT input,uint id : SV_InstanceID)
{
	input.Position=InstancePosition(input.Position,id);
    VS_OUTPUT output = (VS_OUTPUT)0;
	output.Position = mul(float4(input.Position, 1.0f), gWorldViewProj);
	output.Color    = input.Color;
	output.UV = input.UV;
	output.WorldPosition = mul(float4(input.Position, 1.0f), gWorld).xyz;
	output.Normal = mul(input.Normal, (float3x3)gWorldInverseTranspose);
	
	return output;
}

// ------------------------
// Pixel shader
// ------------------------
Texture2D gNearMap;
float4x4 gNearProjection;
float SampleCascade(Texture2D depthMap, float3 p, float nl)
{
    float2 uv = p.xy * float2(0.5,-0.5) + 0.5;
    if (any(uv < 0) || any(uv > 1) || p.z < 0 || p.z > 1) return 1;
    // Bound the grazing-angle bias and account for the width of the filter.
    float slope = min(3.0, sqrt(saturate(1-nl*nl)) / max(nl,.1));
    float depth = p.z - .28*gShadowBias - slope*(.24*gShadowBias + .5*gShadowTexelSize.x);
    if (gShadowTexelSize.x == 0) return depthMap.SampleCmpLevelZero(gShadowSampler,uv,depth);
    float visibility = 0;
    [unroll] for (int y=-1; y<=1; ++y)
        [unroll] for (int x=-1; x<=1; ++x)
        {
            float weight = (2-abs(x))*(2-abs(y));
            visibility += weight*depthMap.SampleCmpLevelZero(gShadowSampler,uv+float2(x,y)*gShadowTexelSize,depth);
        }
    return visibility / 16;
}
float EdgeFade(float3 p, float start, float end)
{
    float3 extent = abs(float3(p.xy,p.z*2-1));
    return smoothstep(start,end,max(extent.x,max(extent.y,extent.z)));
}
float ShadowVisibility(float3 worldPosition, float nl, out float3 coverageColor)
{
    coverageColor = 0;
    if (!gUseShadowMap) return 1;
    // Both maps are orthographic, w is always 1.
    float3 closePos=mul(float4(worldPosition,1),gNearProjection).xyz;
    float fade=EdgeFade(closePos,.78,.97);
    float3 farPos=mul(float4(worldPosition,1),gLightViewProjection).xyz;
    float edge=EdgeFade(farPos,.92,.995);
    coverageColor=lerp(float3(.04,.7,.25),float3(.95,.36,.04)*(1-edge),fade);
    if (fade==0) return SampleCascade(gNearMap,closePos,nl);
    float wide=lerp(SampleCascade(gShadowMap,farPos,nl),1,edge);
    if (fade==1) return wide;
    return lerp(SampleCascade(gNearMap,closePos,nl),wide,fade);
}
float ConcreteNoise(float3 p)
{
	float3 cell = floor(p);
	float3 f = frac(p);
	f = f*f*(3.0f-2.0f*f);
	float value = 0.0f;
	[unroll] for (int z=0;z<2;++z)
	[unroll] for (int y=0;y<2;++y)
	[unroll] for (int x=0;x<2;++x)
	{
		float3 offset = float3(x,y,z);
		float3 w = lerp(1.0f-f,f,offset);
		value += w.x*w.y*w.z*frac(sin(dot(cell+offset,float3(12.9898f,78.233f,37.719f)))*43758.5453f);
	}
	return value;
}
float4 gLocalLights[24];
int gLightCount = 0;
float3 BRDF(float3 n,float3 v,float3 light,float3 base,float rough,float metal)
{
    float3 h = normalize(v + light + float3(0,0.00001f,0));
	float nl = saturate(dot(n, light));
	float nv = max(saturate(dot(n, v)), 0.001f);
	float nh = saturate(dot(n, h));
	float vh = saturate(dot(v, h));
	float a2 = rough * rough * rough * rough;
	float d = nh * nh * (a2 - 1.0f) + 1.0f;
	float distribution = a2 / max(3.14159265f * d * d, 0.000001f);
	float k = (rough + 1.0f) * (rough + 1.0f) / 8.0f;
	float geometry = (nv / (nv * (1.0f-k)+k)) * (nl / (nl * (1.0f-k)+k));
	float3 f0 = lerp(float3(0.04f,0.04f,0.04f), base, metal);
	float3 fresnel = f0 + (1.0f-f0)*pow(1.0f-vh,5.0f);
	float3 specular = distribution * geometry * fresnel / max(4.0f*nv*nl,0.001f);
	float3 diffuse = (1.0f-fresnel)*(1.0f-metal)*base/3.14159265f;
	return (diffuse+specular)*nl;
}
uint gObjectId=0;
int gViewMode=0;
float gOrthoRange=0;
float4 PS(VS_OUTPUT input,out uint objectId : SV_Target1) : SV_Target0
{
    objectId=gObjectId;
	float3 n = normalize(input.Normal + float3(0, 0.00001f, 0));
	// Derivative-based tangent frame, including mirrored UV handedness.
	float3 dpdx = ddx(input.WorldPosition);
	float3 dpdy = ddy(input.WorldPosition);
	float2 duvdx = ddx(input.UV);
	float2 duvdy = ddy(input.UV);
	float det = duvdx.x * duvdy.y - duvdx.y * duvdy.x;
	float3 tangent = (dpdx * duvdy.y - dpdy * duvdx.y) * (det < 0.0f ? -1.0f : 1.0f);
	float3 bitangent = (dpdy * duvdx.x - dpdx * duvdy.x) * (det < 0.0f ? -1.0f : 1.0f);
	tangent -= n * dot(n, tangent);
	float3 mapped = gNormalMap.Sample(gSamplerState, input.UV).xyz * 2.0f - 1.0f;
	if (gUseNormalMap && abs(det) > 1e-10f && dot(tangent,tangent) > 1e-12f)
	{
		tangent = normalize(tangent);
		float3 b = cross(n, tangent);
		b *= dot(b, bitangent) < 0.0f ? -1.0f : 1.0f;
		float3 perturbed = mapped.x * tangent + mapped.y * b + mapped.z * n;
		if (dot(perturbed, perturbed) > 1e-8f) n = normalize(perturbed);
	}
	float3 light = normalize(gSunDirection);
	float3 v = normalize(gCameraPosition - input.WorldPosition + float3(0,0.00001f,0));
    // Use geometric normals for shadow bias, independent of the normal texture.
    float nl = saturate(dot(normalize(input.Normal + float3(0,.00001,0)),light));
    float2 mr = gUseMetallicRoughnessMap ? gMetallicRoughnessMap.Sample(gSamplerState, input.UV).gb : float2(1.0f, 1.0f);
	float rough = clamp(gRoughness * mr.x, 0.045f, 1.0f);
	float metal = saturate(gMetallic * mr.y);
	float3 base = gUseBaseColorMap ? gBaseColorMap.Sample(gSamplerState, input.UV).rgb : saturate(input.Color);
	if(gTerrain)
    {
        float3 w=saturate(input.Color);
        float4 layers=float4(w,saturate(1-w.x-w.y-w.z));
        float grit=ConcreteNoise(input.WorldPosition*8);
        float rock=ConcreteNoise(input.WorldPosition*float3(1.3,4,1.3));
        float3 snow=float3(.64,.74,.85)*(.94+.12*grit);
        float3 soil=float3(.16,.14,.12)*(.6+.65*grit);
        float3 needles=float3(.035,.09,.055)*(.72+.55*rock);
        float3 stone=float3(.22,.24,.27)*(.6+.6*rock+.15*grit);
        float3 painted=snow*layers.x+soil*layers.y+needles*layers.z+stone*layers.w;
        base=painted*(gUseBaseColorMap ? 2*base : 1);
        rough=clamp(rough*dot(layers,float4(.79,1.04,.98,.69))+.06*(grit-.5),.045,1);
    }
    if (gUseConcrete)
	{
		float coarse = ConcreteNoise(input.WorldPosition*0.7f);
		float grain = ConcreteNoise(input.WorldPosition*18.0f);
		float stains = smoothstep(0.35f,0.65f,ConcreteNoise(input.WorldPosition*0.19f));
		base = lerp(float3(0.26f,0.25f,0.23f),float3(0.37f,0.35f,0.32f),coarse);
		base *= lerp(0.86f,1.0f,stains)*(0.94f+0.12f*grain);
		base *= lerp(1.0f, 0.78f, saturate(n.y));
		rough = clamp(0.78f+0.18f*grain,0.045f,1.0f);
		metal = 0.0f;
	}
	if (gWeathering > 0)
    {
        float3 p = input.WorldPosition;
        float grain = ConcreteNoise(p * 17);
        float drift = ConcreteNoise(p * .61);
        float layer = .58 + .28*grain + .43*drift + .15*ConcreteNoise(p*float3(2,.13,2));
        base *= lerp(1,layer,gWeathering);
    }
    if(gWater)
    {
        float2 p=input.WorldPosition.xz;
        float2 slope=float2(sin(dot(p,float2(3.1,1.3))+gWaveTime),
                            cos(dot(p,float2(2.4,-5.7))-gWaveTime*1.35));
        n=normalize(n+float3(slope.x,0,slope.y)*.055);
        base=lerp(base,gFogColor*.6,pow(1-saturate(dot(n,v)),4));
    }
    // Widen sub-pixel highlights from rapidly varying mapped normals.
    float3 nx=ddx(n), ny=ddy(n);
    float variance=min(.12,.25*(dot(nx,nx)+dot(ny,ny)));
    rough=sqrt(saturate(rough*rough+variance));
    Coverage(input.Position.xy);
    float3 diffuseColor=base*(1-metal)*.96;
    float3 radiance = diffuseColor*gAmbientColor*(.68+.32*n.y);
    // Approximate diffuse irradiance with the broadest prefiltered sky mip.
    if (gSkyFill > 0)
        radiance += diffuseColor*max(0,gEnvironment.SampleLevel(gProbeSampler,n,5).rgb)*gSkyFill;
    if (gEnvironmentStrength > 0)
    {
        float nv = saturate(dot(n,v));
        float3 f0 = lerp(float3(.04,.04,.04),base,metal);
        float3 fresnel = f0 + (max(1-rough,f0)-f0)*pow(1-nv,5);
        float3 probe = gEnvironment.SampleLevel(gProbeSampler,reflect(-v,n),rough*5).rgb;
        radiance += max(probe,0)*fresnel*gEnvironmentStrength;
    }
    float3 cascadeColor;
    float visibility=ShadowVisibility(input.WorldPosition,nl,cascadeColor);
    radiance += BRDF(n,v,light,base,rough,metal)*gSunColor*gSunIntensity*visibility;
    [loop] for (int idx=0;idx<gLightCount;++idx)
    {
        float4 source=gLocalLights[idx*3];
        float4 energy=gLocalLights[idx*3+1];
        float4 axis=gLocalLights[idx*3+2];
        float3 delta=source.xyz-input.WorldPosition;
        float d2=max(dot(delta,delta),.001);
        float3 l=delta*rsqrt(d2);
        float attenuation=saturate(1-d2/(source.w*source.w));
        attenuation=attenuation*attenuation/(1+d2);
        if(axis.w>=0)
        {
            float angle=dot(-l,axis.xyz)*rsqrt(max(dot(axis.xyz,axis.xyz),.00001));
            attenuation*=smoothstep(axis.w, min(1,axis.w+.16),angle);
        }
        radiance+=BRDF(n,v,l,base,rough,metal)*energy.rgb*(energy.w*attenuation);
    }
    // HDR vertex colors carry emissive panes and lamps on the parent mesh.
    radiance += max(gEmission,step(1.001,max(input.Color.r,max(input.Color.g,input.Color.b)))) * input.Color;
	float distanceToCamera = length(gCameraPosition - input.WorldPosition);
	float transmittance = exp(-max(gFogDensity, 0.0f) * distanceToCamera);
	radiance = lerp(max(gFogColor, 0.0f), radiance, transmittance);
    if(gViewMode==1) radiance=base;
    if(gViewMode==2) radiance=.5+.5*n;
    if(gViewMode==3) radiance=rough.xxx;
    if(gViewMode==4) radiance=metal.xxx;
    float depthValue=gOrthoRange>0?input.Position.z*gOrthoRange:rcp(max(input.Position.w,.00001f));
    if(gViewMode==5) radiance=saturate(depthValue/80.0f).xxx;
    if(gViewMode==6) radiance=float3(.12,.6,1);
    if(gViewMode==7) radiance=visibility.xxx;
    if(gViewMode==8) radiance=cascadeColor;
	// Linear scene radiance; exposure and filmic curve belong to the HDR composite.
	return float4(min(radiance * max(gExposure, 0.0f), 10000.0f),1.0f+min(60000.0f,depthValue));
}

// ------------------------
// Technique
// ------------------------
technique11 DefaultTechnique
{
	pass P0
	{
		SetVertexShader( CompileShader(vs_5_0, VS()) );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader(ps_5_0, PS()) );
	}
}

void ShadowCoverage(float4 position : SV_POSITION)
{
    Coverage(position.xy);
}
// Depth-only pass. Bind a shadow DSV with no color target before drawing.
float4 ShadowVS(VS_INPUT input,uint id : SV_InstanceID) : SV_POSITION
{
    input.Position=InstancePosition(input.Position,id);
	return mul(mul(float4(input.Position, 1.0f), gWorld), gLightViewProjection);
}
DepthStencilState ShadowDepthState
{
	DepthEnable = TRUE;
	DepthWriteMask = ALL;
	DepthFunc = LESS_EQUAL;
	StencilEnable = FALSE;
};
technique11 ShadowDepthTechnique
{
	pass P0
	{
		SetDepthStencilState(ShadowDepthState, 0);
		SetVertexShader(CompileShader(vs_5_0, ShadowVS()));
		SetGeometryShader(NULL);
		SetPixelShader(CompileShader(ps_5_0, ShadowCoverage()));
	}
}
