#include "ui.h"
#include "font8x8.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define MAX_VERTS (6 * 4096)

struct UiVertex { float x,y,z,w; DWORD color; float u,v; };
static UiVertex s_colorVerts[MAX_VERTS];
static UiVertex s_imageVerts[6];
static UiVertex s_textVerts[MAX_VERTS];
static int s_colorCount=0, s_imageCount=0, s_textCount=0;
static unsigned int s_backBufferWidth=1280, s_backBufferHeight=720;

static const int kBones[][2] = {
    {HipCenter,Spine},{Spine,ShoulderCenter},{ShoulderCenter,Head},
    {ShoulderCenter,ShoulderLeft},{ShoulderLeft,ElbowLeft},{ElbowLeft,WristLeft},{WristLeft,HandLeft},
    {ShoulderCenter,ShoulderRight},{ShoulderRight,ElbowRight},{ElbowRight,WristRight},{WristRight,HandRight},
    {HipCenter,HipLeft},{HipLeft,KneeLeft},{KneeLeft,AnkleLeft},{AnkleLeft,FootLeft},
    {HipCenter,HipRight},{HipRight,KneeRight},{KneeRight,AnkleRight},{AnkleRight,FootRight}
};
static const int kBoneCount=sizeof(kBones)/sizeof(kBones[0]);

static float ClipX(float px) { return px*(2.0f/(float)s_backBufferWidth)-1.0f; }
static float ClipY(float py) { return 1.0f-py*(2.0f/(float)s_backBufferHeight); }
static void SetVertex(UiVertex* v,float x,float y,DWORD c,float u,float vv) {
    x *= (float)s_backBufferWidth/(float)SCREEN_W;
    y *= (float)s_backBufferHeight/(float)SCREEN_H;
    v->x=ClipX(x); v->y=ClipY(y); v->z=0.5f; v->w=1.0f;
    v->color=c; v->u=u; v->v=vv;
}
static void PushQuad(UiVertex* dst,int& count,float x,float y,float w,float h,
                     DWORD c,float u0=0,float v0=0,float u1=0,float v1=0) {
    if(count+6>MAX_VERTS) return;
    SetVertex(&dst[count+0],x,y,c,u0,v0);
    SetVertex(&dst[count+1],x+w,y,c,u1,v0);
    SetVertex(&dst[count+2],x,y+h,c,u0,v1);
    SetVertex(&dst[count+3],x+w,y,c,u1,v0);
    SetVertex(&dst[count+4],x+w,y+h,c,u1,v1);
    SetVertex(&dst[count+5],x,y+h,c,u0,v1);
    count+=6;
}
static void PushLine(UiVertex* dst,int& count,float x1,float y1,float x2,float y2,
                     float thickness,DWORD color) {
    if(count+6>MAX_VERTS) return;
    float dx=x2-x1,dy=y2-y1;
    float len=(float)sqrt(dx*dx+dy*dy);
    if(len<0.01f) return;
    float nx=-dy*(thickness*0.5f)/len, ny=dx*(thickness*0.5f)/len;
    float ax=x1+nx, ay=y1+ny, bx=x2+nx, by=y2+ny;
    float cx=x2-nx, cy=y2-ny, dx2=x1-nx, dy2=y1-ny;
    SetVertex(&dst[count++],ax,ay,color,0,0);
    SetVertex(&dst[count++],bx,by,color,0,0);
    SetVertex(&dst[count++],dx2,dy2,color,0,0);
    SetVertex(&dst[count++],bx,by,color,0,0);
    SetVertex(&dst[count++],cx,cy,color,0,0);
    SetVertex(&dst[count++],dx2,dy2,color,0,0);
}

MocapUI::MocapUI() : d3d_(0),device_(0),cameraTexture_(0),fontTexture_(0),
    vertexShader_(0),colorShader_(0),textureShader_(0),vertexDecl_(0),
    vertexBuffer_(0),cameraReady_(false) {}

bool MocapUI::CompileShader(const char* src,const char* profile,void** output) {
    ID3DXBuffer* code=0; ID3DXBuffer* errors=0;
    HRESULT hr=D3DXCompileShader(src,(UINT)strlen(src),0,0,"main",profile,0,&code,&errors,0);
    if(FAILED(hr)) {
        if(errors) { OutputDebugStringA((const char*)errors->GetBufferPointer()); errors->Release(); }
        return false;
    }
    if(errors) errors->Release();
    if(profile[0]=='v' || (profile[0]=='x' && profile[1]=='v'))
        hr=device_->CreateVertexShader((DWORD*)code->GetBufferPointer(),(IDirect3DVertexShader9**)output);
    else
        hr=device_->CreatePixelShader((DWORD*)code->GetBufferPointer(),(IDirect3DPixelShader9**)output);
    code->Release();
    return SUCCEEDED(hr);
}
bool MocapUI::BuildFontTexture() {
    HRESULT hr=device_->CreateTexture(128,48,1,0,D3DFMT_LIN_A8R8G8B8,
                                      D3DPOOL_DEFAULT,&fontTexture_,0);
    if(FAILED(hr)) {
        OutputDebugStringA("[x360-mocap] Font CreateTexture failed\\r\\n");
        return false;
    }
    D3DLOCKED_RECT lock;
    if(FAILED(fontTexture_->LockRect(0,&lock,0,0))) {
        OutputDebugStringA("[x360-mocap] Font LockRect failed\\r\\n");
        fontTexture_->Release(); fontTexture_=0;
        return false;
    }
    for(int c=32;c<127;++c) {
        int ox=((c-32)%16)*8, oy=((c-32)/16)*8;
        for(int gy=0;gy<8;++gy) {
            DWORD* row=(DWORD*)((BYTE*)lock.pBits+(oy+gy)*lock.Pitch);
            unsigned char bits=font8x8_basic[c][gy];
            for(int gx=0;gx<8;++gx)
                row[ox+gx]=((bits>>gx)&1)?0xFFFFFFFF:0x00FFFFFF;
        }
    }
    fontTexture_->UnlockRect(0);
    return true;
}
bool MocapUI::Initialize() {
    OutputDebugStringA("[x360-mocap] UI init: entering Direct3DCreate9\r\n");
    d3d_=Direct3DCreate9(D3D_SDK_VERSION);
    if(!d3d_) { OutputDebugStringA("[x360-mocap] Direct3DCreate9 failed\\r\\n"); return false; }
    OutputDebugStringA("[x360-mocap] UI init: Direct3DCreate9 succeeded\r\n");
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp,sizeof(pp));
    XVIDEO_MODE videoMode;
    ZeroMemory(&videoMode,sizeof(videoMode));
    OutputDebugStringA("[x360-mocap] UI init: querying video mode\r\n");
    XGetVideoMode(&videoMode);
    s_backBufferWidth=videoMode.dwDisplayWidth;
    s_backBufferHeight=videoMode.dwDisplayHeight;
    if(!s_backBufferWidth || !s_backBufferHeight) {
        s_backBufferWidth=1280; s_backBufferHeight=720;
    }
    if(s_backBufferWidth>1280) s_backBufferWidth=1280;
    if(s_backBufferHeight>720) s_backBufferHeight=720;
    pp.BackBufferWidth=s_backBufferWidth; pp.BackBufferHeight=s_backBufferHeight;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8; pp.BackBufferCount=1;
    pp.Windowed=FALSE;
    pp.FullScreen_RefreshRateInHz=60;
    pp.hDeviceWindow=NULL;
    pp.MultiSampleType=D3DMULTISAMPLE_NONE;
    pp.EnableAutoDepthStencil=TRUE;
    pp.AutoDepthStencilFormat=D3DFMT_D24S8;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
    OutputDebugStringA("[x360-mocap] UI init: entering CreateDevice\r\n");
    HRESULT hr=d3d_->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,0,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device_);
    if(FAILED(hr)) {
        char message[96];
        sprintf(message,"[x360-mocap] CreateDevice failed: 0x%08lx\\r\\n",(unsigned long)hr);
        OutputDebugStringA(message);
        return false;
    }
    OutputDebugStringA("[x360-mocap] UI init: CreateDevice succeeded\r\n");
    D3DVIEWPORT9 viewport;
    viewport.X=0; viewport.Y=0;
    viewport.Width=s_backBufferWidth; viewport.Height=s_backBufferHeight;
    viewport.MinZ=0.0f; viewport.MaxZ=1.0f;
    device_->SetViewport(&viewport);

    // Verify the actual full-screen swap chain before any shader or vertex
    // resource is created. This also prevents an uninitialized black front
    // buffer while later initialization is running.
    device_->Clear(0,0,D3DCLEAR_TARGET,0xFF203850,1.0f,0);
    OutputDebugStringA("[x360-mocap] UI init: entering initial Present\r\n");
    HRESULT initialPresent=device_->Present(0,0,0,0);
    OutputDebugStringA("[x360-mocap] UI init: initial Present returned\r\n");
    if(FAILED(initialPresent)) {
        char message[96];
        sprintf(message,"[x360-mocap] Initial full-screen Present failed: 0x%08lx\\r\\n",(unsigned long)initialPresent);
        OutputDebugStringA(message);
    }

    device_->SetRenderState(D3DRS_HALFPIXELOFFSET,TRUE);
    device_->SetRenderState(D3DRS_ZENABLE,FALSE);
    device_->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
    device_->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    device_->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
    device_->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    device_->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    device_->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);

    static const D3DVERTEXELEMENT9 decl[]={
        {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_D3DCOLOR,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0},
        {0,20,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0},
        D3DDECL_END()
    };
    OutputDebugStringA("[x360-mocap] UI init: creating vertex declaration\r\n");
    hr=device_->CreateVertexDeclaration(decl,&vertexDecl_);
    if(FAILED(hr)) { OutputDebugStringA("[x360-mocap] CreateVertexDeclaration failed\\r\\n"); Shutdown(); return false; }
    OutputDebugStringA("[x360-mocap] UI init: creating vertex buffer\r\n");
    hr=device_->CreateVertexBuffer(sizeof(UiVertex)*MAX_VERTS*3,
        D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&vertexBuffer_,0);
    if(FAILED(hr)) { OutputDebugStringA("[x360-mocap] CreateVertexBuffer failed\\r\\n"); Shutdown(); return false; }

    static const char* vs=
        "struct VI{float4 p:POSITION;float4 c:COLOR0;float2 t:TEXCOORD0;}"
        "struct VO{float4 p:POSITION;float4 c:COLOR0;float2 t:TEXCOORD0;}"
        "VO main(VI i){VO o;o.p=i.p;o.c=i.c;o.t=i.t;return o;}";
    static const char* psColor="float4 main(float4 c:COLOR0):COLOR{return c;}";
    static const char* psTexture="sampler s0:register(s0);float4 main(float4 c:COLOR0,float2 t:TEXCOORD0):COLOR{return tex2D(s0,t)*c;}";
    OutputDebugStringA("[x360-mocap] UI init: compiling vertex shader\r\n");
    if(!CompileShader(vs,"xvs_3_0",(void**)&vertexShader_)) { OutputDebugStringA("[x360-mocap] Vertex shader compile/create failed\\r\\n"); Shutdown(); return false; }
    OutputDebugStringA("[x360-mocap] UI init: compiling color pixel shader\r\n");
    if(!CompileShader(psColor,"xps_3_0",(void**)&colorShader_)) { OutputDebugStringA("[x360-mocap] Color pixel shader compile/create failed\\r\\n"); Shutdown(); return false; }
    OutputDebugStringA("[x360-mocap] UI init: compiling optional texture shader\r\n");
    if(!CompileShader(psTexture,"xps_3_0",(void**)&textureShader_))
        OutputDebugStringA("[x360-mocap] Optional texture shader unavailable; camera panel disabled\\r\\n");

    // Xenon requires linear-layout textures for CPU-written image data.
    hr=device_->CreateTexture(640,480,1,0,D3DFMT_LIN_A8R8G8B8,
                              D3DPOOL_DEFAULT,&cameraTexture_,0);
    if(FAILED(hr)) cameraTexture_=0;
    OutputDebugStringA("[x360-mocap] UI init: complete\r\n");
    return true;
}
void MocapUI::Shutdown() {
    if(cameraTexture_) { cameraTexture_->Release(); cameraTexture_=0; }
    if(fontTexture_) { fontTexture_->Release(); fontTexture_=0; }
    if(vertexBuffer_) { vertexBuffer_->Release(); vertexBuffer_=0; }
    if(vertexDecl_) { vertexDecl_->Release(); vertexDecl_=0; }
    if(vertexShader_) { vertexShader_->Release(); vertexShader_=0; }
    if(colorShader_) { colorShader_->Release(); colorShader_=0; }
    if(textureShader_) { textureShader_->Release(); textureShader_=0; }
    if(device_) { device_->Release(); device_=0; }
    if(d3d_) { d3d_->Release(); d3d_=0; }
}
bool MocapUI::UpdateCamera(const BYTE* pixels,unsigned int pitch) {
    if(!device_||!cameraTexture_||!pixels||pitch<640*4) return false;
    D3DLOCKED_RECT lock;
    if(FAILED(cameraTexture_->LockRect(0,&lock,0,0))) return false;
    for(unsigned int y=0;y<480;++y)
        memcpy((BYTE*)lock.pBits+y*lock.Pitch,pixels+y*pitch,640*4);
    cameraTexture_->UnlockRect(0);
    cameraReady_=true;
    return true;
}
void MocapUI::FillRect(float x,float y,float w,float h,DWORD color) {
    PushQuad(s_colorVerts,s_colorCount,x,y,w,h,color);
}
void MocapUI::Line(float x1,float y1,float x2,float y2,DWORD color,float width) {
    PushLine(s_colorVerts,s_colorCount,x1,y1,x2,y2,width,color);
}
void MocapUI::Text(float x,float y,float scale,DWORD color,const char* value) {
    if(!value) return;
    float cx=x;
    for(const char* p=value;*p && s_textCount+6<MAX_VERTS;++p) {
        unsigned char ch=(unsigned char)*p;
        if(ch<32||ch>126) ch='?';
        const unsigned char* glyph=font8x8_basic[ch];
        for(int gy=0;gy<8;++gy) {
            int gx=0;
            while(gx<8) {
                while(gx<8 && !(glyph[gy]&(1u<<gx))) ++gx;
                if(gx>=8) break;
                int runStart=gx;
                while(gx<8 && (glyph[gy]&(1u<<gx))) ++gx;
                PushQuad(s_textVerts,s_textCount,cx+runStart*scale,y+gy*scale,
                         (gx-runStart)*scale,scale,color);
            }
        }
        cx+=8*scale;
    }
}
void MocapUI::DrawSkeleton(const MocapFrame* frame,float x,float y,float w,float h) {
    FillRect(x,y,w,h,0xFF101820);
    if(!frame) { Text(x+20,y+24,2.0f,0xFF8DA6B8,"WAITING FOR SKELETON"); return; }
    float px[MOCAP_JOINT_COUNT],py[MOCAP_JOINT_COUNT];
    for(unsigned int i=0;i<MOCAP_JOINT_COUNT;++i) {
        const JointSample& j=frame->joints[i];
        // The panel is a 2D projection of the captured 3D points. Z affects
        // perspective scale, so depth is not thrown away in the live view.
        float perspective = 1.0f / (1.0f + j.z * 0.10f);
        px[i]=x+w*0.5f+j.x*w*0.48f*perspective;
        py[i]=y+h*0.78f-j.y*h*0.45f*perspective;
    }
    for(int b=0;b<kBoneCount;++b) {
        int a=kBones[b][0],z=kBones[b][1];
        if(frame->joints[a].tracked&&frame->joints[z].tracked)
            Line(px[a],py[a],px[z],py[z],0xFF38D6C5,4.0f);
    }
    for(unsigned int j=0;j<MOCAP_JOINT_COUNT;++j)
        if(frame->joints[j].tracked) FillRect(px[j]-5,py[j]-5,10,10,0xFFFFD166);
}
void MocapUI::Render(const char* status,const char* streamStatus,bool recording,bool playing,
    bool hasLiveSkeleton,const MocapFrame* liveFrame,const MocapFrame* playbackFrame,
    unsigned int takeIndex,unsigned int takeCount,unsigned int frameCount) {
    if(!device_||!vertexBuffer_) return;
    s_colorCount=s_imageCount=s_textCount=0;
    FillRect(0,0,SCREEN_W,SCREEN_H,0xFF080D14);
    FillRect(24,20,1232,72,0xFF172433);
    Text(48,34,3.0f,0xFFEAF4FF,"X360 MOCAP / KINECT MOTION CAPTURE");
    Text(930,44,2.0f,recording?0xFFFF5757:(playing?0xFF62D6A7:0xFF62D6A7),
         recording?"RECORDING":(playing?"PLAYBACK":"READY"));

    FillRect(24,112,600,430,0xFF172433);
    FillRect(644,112,612,430,0xFF172433);
    Text(44,124,2.0f,0xFFB9D5E8,"CAMERA / RGB 640 X 480");
    Text(664,124,2.0f,0xFFB9D5E8,"3D SKELETON / XYZ METRES");
    if(cameraReady_&&cameraTexture_) {
        PushQuad(s_imageVerts,s_imageCount,79,158,490,368,0xFFFFFFFF,0,0,1,1);
    } else {
        FillRect(40,158,568,368,0xFF0D151E);
        Text(74,300,3.0f,0xFF8DA6B8,"NO RGB FRAME");
        Text(74,340,1.8f,0xFF8DA6B8,"CHECK KINECT / COLOR STREAM");
    }
    const MocapFrame* shown=playing?playbackFrame:(hasLiveSkeleton?liveFrame:0);
    DrawSkeleton(shown,660,158,580,368);
    Text(676,496,2.0f,0xFFB9D5E8,
         playing?"PLAYING SAVED 3D TAKE":(hasLiveSkeleton?"LIVE 3D TRACKING":"NO TRACKED PLAYER"));

    FillRect(24,558,1232,138,0xFF172433);
    Text(44,572,2.2f,0xFFEAF4FF,status?status:"");
    char info[128];
    sprintf(info,"TAKE %03u / %03u    FRAMES: %u",takeIndex,takeCount,frameCount);
    Text(44,608,2.0f,0xFF8DA6B8,info);
    Text(44,632,1.7f,0xFF62D6A7,streamStatus?streamStatus:"Streaming off");
    Text(44,664,1.8f,0xFFEAF4FF,"A RECORD / STOP+SAVE    X PLAY / STOP    B LIVE    D-PAD SELECT TAKE");

    void* memory=0;
    if(SUCCEEDED(vertexBuffer_->Lock(0,0,&memory,0))) {
        BYTE* out=(BYTE*)memory;
        memcpy(out,s_colorVerts,s_colorCount*sizeof(UiVertex));
        memcpy(out+s_colorCount*sizeof(UiVertex),s_imageVerts,s_imageCount*sizeof(UiVertex));
        memcpy(out+(s_colorCount+s_imageCount)*sizeof(UiVertex),s_textVerts,s_textCount*sizeof(UiVertex));
        vertexBuffer_->Unlock();

        device_->BeginScene();
        device_->Clear(0,0,D3DCLEAR_TARGET,0xFF080D14,1.0f,0);
        device_->SetVertexDeclaration(vertexDecl_);
        device_->SetStreamSource(0,vertexBuffer_,0,sizeof(UiVertex));
        device_->SetVertexShader(vertexShader_);
        device_->SetPixelShader(colorShader_);
        device_->SetTexture(0,0);
        if(s_colorCount) device_->DrawPrimitive(D3DPT_TRIANGLELIST,0,s_colorCount/3);
        if(s_imageCount&&cameraTexture_&&textureShader_) {
            device_->SetPixelShader(textureShader_);
            device_->SetTexture(0,cameraTexture_);
            device_->DrawPrimitive(D3DPT_TRIANGLELIST,s_colorCount,s_imageCount/3);
        }
        if(s_textCount) {
            device_->SetPixelShader(colorShader_);
            device_->SetTexture(0,0);
            device_->DrawPrimitive(D3DPT_TRIANGLELIST,s_colorCount+s_imageCount,s_textCount/3);
        }
        device_->SetTexture(0,0);
        device_->EndScene();
    } else {
        OutputDebugStringA("[x360-mocap] Vertex buffer Lock failed; frame not drawn\\r\\n");
    }
    // Present even on a transient vertex-buffer lock failure so the user
    // never gets a permanently stale/black front buffer.
    HRESULT presentResult=device_->Present(0,0,0,0);
    static bool reportedPresentFailure=false;
    if(FAILED(presentResult) && !reportedPresentFailure) {
        char message[96];
        sprintf(message,"[x360-mocap] Present failed: 0x%08lx\\r\\n",(unsigned long)presentResult);
        OutputDebugStringA(message);
        reportedPresentFailure=true;
    }
}
