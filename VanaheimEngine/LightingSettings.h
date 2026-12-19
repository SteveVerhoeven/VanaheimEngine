#pragma once

// Scene-owned lighting values. No graphics API types or editor dependencies.
struct LocalLight
{
    float position[3] = {0, 3, 0};
    float radius = 9;
    float color[3] = {1, .49f, .17f};
    float intensity = 0;
    float direction[3] = {0, -1, 0};
    float coneCosine = -1; // negative selects an omnidirectional light
};
struct LightingSettings
{
    static constexpr int Capacity = 8;
    LocalLight lights[Capacity]{};
    float direction[3] = { -0.45f, 0.8f, -0.35f };
    float color[3] = { 1.0f, 0.96f, 0.88f };
    float ambient[3] = { 0.15f, 0.15f, 0.15f };
    float intensity = 2.5f;
    float exposure = 1.0f;
    float environment = .65f;
    float occlusion = .85f;
    float bloom = .14f;
    float saturation = 1.f;
    float contrast = 1.f;
    float clouds = .65f;
    float antiAlias = .75f;
    float fogDensity = 0.0f;
    float fogColor[3] = { 0.35f, 0.40f, 0.45f };
    float skyZenith[3] = { 0.13f, 0.20f, 0.28f };
    float shadowCenter[3] = { 0.0f, 0.0f, 0.0f };
    float shadowRadius = 50.0f;
    float shadowSoftness = 1.f; // PCF sample spacing in texels
    float shadowBias = .001f; // fraction of each cascade's depth range
    float skyFill = .3f; // diffuse light from the sky probe
};
