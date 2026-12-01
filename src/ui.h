#pragma once
#include <xtl.h>
#include <d3d9.h>
#include <d3dx9.h>
#include "mocap.h"

class MocapUI {
public:
    MocapUI();
    bool Initialize();
    void Shutdown();
    bool UpdateCamera(const BYTE* pixels, unsigned int pitch);
    void Render(const char* status, bool recording, bool playing,
                bool hasLiveSkeleton, const MocapFrame* liveFrame,
                const MocapFrame* playbackFrame, unsigned int takeIndex,
                unsigned int takeCount, unsigned int frameCount);
private:
    IDirect3D9* d3d_;
    IDirect3DDevice9* device_;
    IDirect3DTexture9* cameraTexture_;
    ID3DXFont* font_;
    bool cameraReady_;
    void FillRect(float x, float y, float w, float h, DWORD color);
    void Line(float x1, float y1, float x2, float y2, DWORD color, float width);
    void Text(float x, float y, const char* value, DWORD color, int size);
    void DrawSkeleton(const MocapFrame* frame, float x, float y, float w, float h);
};
