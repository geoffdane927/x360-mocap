#include "ui.h"
#include <stdio.h>
#include <string.h>

struct UiVertex { float x,y,z,rhw; DWORD color; };
struct TexVertex { float x,y,z,rhw; float u,v; };
#define UI_FVF (D3DFVF_XYZRHW | D3DFVF_DIFFUSE)
#define TEX_FVF (D3DFVF_XYZRHW | D3DFVF_TEX1)

static const int kBones[][2] = {
    {HipCenter,Spine},{Spine,ShoulderCenter},{ShoulderCenter,Head},
    {ShoulderCenter,ShoulderLeft},{ShoulderLeft,ElbowLeft},
    {ElbowLeft,WristLeft},{WristLeft,HandLeft},
    {ShoulderCenter,ShoulderRight},{ShoulderRight,ElbowRight},
    {ElbowRight,WristRight},{WristRight,HandRight},
    {HipCenter,HipLeft},{HipLeft,KneeLeft},{KneeLeft,AnkleLeft},{AnkleLeft,FootLeft},
    {HipCenter,HipRight},{HipRight,KneeRight},{KneeRight,AnkleRight},{AnkleRight,FootRight}
};
static const int kBoneCount = sizeof(kBones)/sizeof(kBones[0]);

MocapUI::MocapUI()
    : d3d_(0), device_(0), cameraTexture_(0), font_(0), cameraReady_(false) {}
bool MocapUI::Initialize() {
    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d_) return false;
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = 1280;
    pp.BackBufferHeight = 720;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.BackBufferCount = 2;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.Windowed = FALSE;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    HRESULT hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, 0,
                                    D3DCREATE_HARDWARE_VERTEXPROCESSING,
                                    &pp, &device_);
    if (FAILED(hr)) return false;
    hr = device_->CreateTexture(640, 480, 1, D3DUSAGE_DYNAMIC,
                                D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                &cameraTexture_, 0);
    if (FAILED(hr)) cameraTexture_ = 0;
    D3DXCreateFontA(device_, 22, 0, FW_NORMAL, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, DEFAULT_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, "Arial", &font_);
    return true;
}
void MocapUI::Shutdown() {
    if (font_) { font_->Release(); font_ = 0; }
    if (cameraTexture_) { cameraTexture_->Release(); cameraTexture_ = 0; }
    if (device_) { device_->Release(); device_ = 0; }
    if (d3d_) { d3d_->Release(); d3d_ = 0; }
}
bool MocapUI::UpdateCamera(const BYTE* pixels, unsigned int pitch) {
    if (!device_ || !cameraTexture_ || !pixels || pitch < 640*4) return false;
    D3DLOCKED_RECT lock;
    if (FAILED(cameraTexture_->LockRect(0, &lock, 0, D3DLOCK_DISCARD))) return false;
    for (unsigned int y=0; y<480; ++y)
        memcpy((BYTE*)lock.pBits + y*lock.Pitch, pixels + y*pitch, 640*4);
    cameraTexture_->UnlockRect(0);
    cameraReady_ = true;
    return true;
}
void MocapUI::FillRect(float x,float y,float w,float h,DWORD c) {
    if (!device_) return;
    UiVertex v[4]={{x,y,0,1,c},{x+w,y,0,1,c},{x,y+h,0,1,c},{x+w,y+h,0,1,c}};
    device_->SetTexture(0,0); device_->SetFVF(UI_FVF);
    device_->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(UiVertex));
}
void MocapUI::Line(float x1,float y1,float x2,float y2,DWORD c,float width) {
    if (!device_) return;
    UiVertex v[2]={{x1,y1,0,1,c},{x2,y2,0,1,c}};
    device_->SetTexture(0,0); device_->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE,TRUE);
    device_->SetRenderState(D3DRS_LINEWIDTH,*(DWORD*)&width);
    device_->SetFVF(UI_FVF); device_->DrawPrimitiveUP(D3DPT_LINELIST,1,v,sizeof(UiVertex));
}
void MocapUI::Text(float x,float y,const char* value,DWORD color,int size) {
    if (!font_ || !value) return;
    RECT r={(LONG)x,(LONG)y,1260,(LONG)(y+size+8)};
    font_->DrawTextA(0,value,-1,&r,DT_LEFT|DT_NOCLIP,color);
}
void MocapUI::DrawSkeleton(const MocapFrame* frame,float x,float y,float w,float h) {
    FillRect(x,y,w,h,0xFF101820);
    if (!frame) { Text(x+20,y+20,"WAITING FOR SKELETON",0xFF8DA6B8,20); return; }
    float px[MOCAP_JOINT_COUNT], py[MOCAP_JOINT_COUNT];
    for (unsigned int i=0;i<MOCAP_JOINT_COUNT;++i) {
        const JointSample& j=frame->joints[i];
        px[i]=x+w*0.5f + j.x*w*0.55f;
        py[i]=y+h*0.53f - j.y*h*0.55f;
    }
    for(int b=0;b<kBoneCount;++b) {
        int a=kBones[b][0], z=kBones[b][1];
        if(frame->joints[a].tracked && frame->joints[z].tracked)
            Line(px[a],py[a],px[z],py[z],0xFF38D6C5,3.0f);
    }
    for(unsigned int j=0;j<MOCAP_JOINT_COUNT;++j) {
        if(frame->joints[j].tracked) FillRect(px[j]-4,py[j]-4,8,8,0xFFFFD166);
    }
}
void MocapUI::Render(const char* status,bool recording,bool playing,
                     bool hasLiveSkeleton,const MocapFrame* liveFrame,
                     const MocapFrame* playbackFrame,unsigned int takeIndex,
                     unsigned int takeCount,unsigned int frameCount) {
    if(!device_) return;
    device_->Clear(0,0,D3DCLEAR_TARGET,0xFF080D14,1.0f,0);
    if(SUCCEEDED(device_->BeginScene())) {
        FillRect(24,20,1232,72,0xFF172433);
        Text(48,34,"X360 MOCAP  /  KINECT MOTION CAPTURE",0xFFEAF4FF,28);
        Text(930,42,recording?"● RECORDING":(playing?"▶ PLAYBACK":"● READY"),
             recording?0xFFFF5757:0xFF62D6A7,22);

        FillRect(24,112,600,430,0xFF172433);
        FillRect(644,112,612,430,0xFF172433);
        Text(44,124,"CAMERA  /  RGB 640 x 480",0xFFB9D5E8,19);
        Text(664,124,"SKELETON  /  20 JOINTS",0xFFB9D5E8,19);

        if(cameraReady_ && cameraTexture_) {
            TexVertex q[4]={{40,158,0,1,0,0},{608,158,0,1,1,0},
                            {40,526,0,1,0,1},{608,526,0,1,1,1}};
            device_->SetTexture(0,cameraTexture_);
            device_->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
            device_->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
            device_->SetFVF(TEX_FVF);
            device_->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,q,sizeof(TexVertex));
        } else {
            FillRect(40,158,568,368,0xFF0D151E);
            Text(74,300,"NO RGB FRAME",0xFF8DA6B8,26);
            Text(74,340,"Check Kinect connection / color stream",0xFF8DA6B8,18);
        }

        const MocapFrame* shown = playing ? playbackFrame : (hasLiveSkeleton?liveFrame:0);
        DrawSkeleton(shown,660,158,580,368);
        Text(676,496,playing?"PLAYING SAVED TAKE":(hasLiveSkeleton?"LIVE TRACKING":"NO TRACKED PLAYER"),
             playing?0xFF62D6A7:0xFFB9D5E8,18);

        FillRect(24,558,1232,138,0xFF172433);
        Text(44,572,status?status:"",0xFFEAF4FF,20);
        char info[160];
        sprintf(info,"TAKE %03u / %03u     FRAMES: %u",takeIndex,takeCount,frameCount);
        Text(44,608,info,0xFF8DA6B8,18);
        Text(44,654,"A  RECORD / STOP+SAVE     X  PLAY / PAUSE     B  LIVE     D-PAD  SELECT TAKE",
             0xFFEAF4FF,18);
        Text(44,678,"BACK  TOGGLE CAMERA VIEW",0xFF8DA6B8,16);
        device_->EndScene();
    }
    device_->Present(0,0,0,0);
}
