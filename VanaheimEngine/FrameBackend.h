#pragma once
#include "FrameProfiler.h"
struct LightingSettings;

// Borrowed by the scene manager for a single frame. Device state stays in the backend.
class FrameBackend
{
public:
    Profiling::FrameProfiler profiler;
    virtual ~FrameBackend() = default;
    virtual void ClearBackbuffer() = 0;
    virtual void SetGameRenderTarget() = 0;
    virtual bool ResolveGame(const LightingSettings&) = 0;
    virtual void SetCameraRenderTarget() = 0;
    virtual bool ResolveCamera(const LightingSettings&) = 0;
    virtual void SetMainRenderTarget() = 0;
    virtual void PresentBackbuffer() = 0;
    virtual void ShowPlayScreenshot() {} // A host may offer capture after the Play target is resolved.
    virtual void ShowCinematic(bool) {} // Explicitly signal Play end so the recording can close.
};
