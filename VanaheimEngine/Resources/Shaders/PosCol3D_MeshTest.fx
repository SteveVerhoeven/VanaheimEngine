float4x4 gWorldViewProj : WorldViewProjection;
float4x4 gWorldInverseTranspose;
float4x4 gWorld;
float3 gCameraPosition;
float gRoughness = 0.65f;
float gMetallic = 0.0f;

// ------------------------
// Input/Output structs
// ------------------------
struct VS_INPUT
{
	float3 Position : POSITION;
	float3 Color : COLOR;
	float3 Normal : NORMAL;
};
struct VS_OUTPUT
{
	float3 WorldPosition : TEXCOORD0;
	float4 Position : SV_POSITION;			// SV = system variable
	float3 Color : COLOR;
	float3 Normal : NORMAL;
};

// ------------------------
// Vertex shader
// ------------------------
VS_OUTPUT VS(VS_INPUT input)
{
	VS_OUTPUT output = (VS_OUTPUT)0;
	output.Position = mul(float4(input.Position, 1.0f), gWorldViewProj);
	output.Color    = input.Color;
	output.WorldPosition = mul(float4(input.Position, 1.0f), gWorld).xyz;
	output.Normal = mul(input.Normal, (float3x3)gWorldInverseTranspose);
	
	return output;
}

// ------------------------
// Pixel shader
// ------------------------
float4 PS(VS_OUTPUT input) : SV_TARGET
{
	float3 n = normalize(input.Normal + float3(0, 0.00001f, 0));
	float3 light = normalize(float3(-0.45f, 0.8f, -0.35f));
	float3 v = normalize(gCameraPosition - input.WorldPosition + float3(0,0.00001f,0));
	float3 h = normalize(v + light + float3(0,0.00001f,0));
	float nl = saturate(dot(n, light));
	float nv = max(saturate(dot(n, v)), 0.001f);
	float nh = saturate(dot(n, h));
	float vh = saturate(dot(v, h));
	float rough = clamp(gRoughness, 0.045f, 1.0f);
	float metal = saturate(gMetallic);
	float a2 = rough * rough * rough * rough;
	float d = nh * nh * (a2 - 1.0f) + 1.0f;
	float distribution = a2 / max(3.14159265f * d * d, 0.000001f);
	float k = (rough + 1.0f) * (rough + 1.0f) / 8.0f;
	float geometry = (nv / (nv * (1.0f-k)+k)) * (nl / (nl * (1.0f-k)+k));
	float3 base = saturate(input.Color);
	float3 f0 = lerp(float3(0.04f,0.04f,0.04f), base, metal);
	float3 fresnel = f0 + (1.0f-f0)*pow(1.0f-vh,5.0f);
	float3 specular = distribution * geometry * fresnel / max(4.0f*nv*nl,0.001f);
	float3 diffuse = (1.0f-fresnel)*(1.0f-metal)*base/3.14159265f;
	return float4(saturate(base*0.15f + (diffuse+specular)*nl*2.5f),1.0f);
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