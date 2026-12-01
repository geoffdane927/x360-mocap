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
    void Render(const char* status, const char* streamStatus, bool recording, bool playing,
                bool hasLiveSkeleton, const MocapFrame* liveFrame,
                const MocapFrame* playbackFrame, unsigned int takeIndex,
                unsigned int takeCount, unsigned int frameCount);
private:
    IDirect3D9* d3d_;
    IDirect3DDevice9* device_;
    IDirect3DTexture9* cameraTexture_;
    IDirect3DTexture9* fontTexture_;
    IDirect3DVertexShader9* vertexShader_;
    IDirect3DPixelShader9* colorShader_;
    IDirect3DPixelShader9* textureShader_;
    IDirect3DVertexDeclaration9* vertexDecl_;
    IDirect3DVertexBuffer9* vertexBuffer_;
    bool cameraReady_;
    bool BuildFontTexture();
    bool CompileShader(const char* source, const char* profile, void** output);
    void FillRect(float x, float y, float w, float h, DWORD color);
    void Line(float x1, float y1, float x2, float y2, DWORD color, float width);
    void Text(float x, float y, float scale, DWORD color, const char* value);
    void DrawSkeleton(const MocapFrame* frame, float x, float y, float w, float h);
};
