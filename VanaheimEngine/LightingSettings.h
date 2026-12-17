#pragma once

// Scene-owned lighting values. No graphics API types or editor dependencies.
struct LightingSettings
{
    float direction[3] = { -0.45f, 0.8f, -0.35f };
    float color[3] = { 1.0f, 0.96f, 0.88f };
    float ambient[3] = { 0.15f, 0.15f, 0.15f };
    float intensity = 2.5f;
    float exposure = 1.0f;
    float fogDensity = 0.0f;
    float fogColor[3] = { 0.35f, 0.40f, 0.45f };
    float skyZenith[3] = { 0.13f, 0.20f, 0.28f };
    float shadowCenter[3] = { 0.0f, 0.0f, 0.0f };
    float shadowRadius = 50.0f;
};
