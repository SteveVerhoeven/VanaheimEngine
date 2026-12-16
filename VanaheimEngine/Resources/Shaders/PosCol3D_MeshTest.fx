float4x4 gWorldViewProj : WorldViewProjection;
float4x4 gWorldInverseTranspose;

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
	float diffuse = saturate(dot(n, light));
	return float4(input.Color * (0.25f + 0.75f * diffuse), 1.f);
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