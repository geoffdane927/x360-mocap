#include "kinect_nui.h"
#include <nuiapi.h>
#include <stdio.h>
#include <string.h>

static const unsigned int COLOR_WIDTH = 640;
static const unsigned int COLOR_HEIGHT = 480;

KinectNui::KinectNui()
    : initialized_(false), startTick_(0), colorStream_(0) {
    strcpy(status_, "Kinect not initialized");
}
bool KinectNui::Initialize() {
    // Xbox 360 NUI requires both subsystem flags and a hardware-thread
    // selector. Use the XDK's default NUI worker thread, as in its samples.
    const DWORD nuiFlags =
        NUI_INITIALIZE_FLAG_USES_COLOR |
        NUI_INITIALIZE_FLAG_USES_SKELETON;
    HRESULT hr = NuiInitialize(nuiFlags, NUI_INITIALIZE_DEFAULT_HARDWARE_THREAD);
    if (FAILED(hr)) {
        sprintf(status_, "NuiInitialize failed: 0x%08lx", (unsigned long)hr);
        return false;
    }
    hr = NuiSkeletonTrackingEnable(0, 0);
    if (FAILED(hr)) {
        sprintf(status_, "Skeleton tracking failed: 0x%08lx", (unsigned long)hr);
        NuiShutdown();
        return false;
    }
    hr = NuiImageStreamOpen(NUI_IMAGE_TYPE_COLOR,
                           NUI_IMAGE_RESOLUTION_640x480,
                           0, 2, 0, &colorStream_);
    if (FAILED(hr)) {
        sprintf(status_, "Color stream failed: 0x%08lx", (unsigned long)hr);
        NuiSkeletonTrackingDisable();
        NuiShutdown();
        return false;
    }
    initialized_ = true;
    startTick_ = GetTickCount();
    strcpy(status_, "Kinect color + skeleton active");
    return true;
}
void KinectNui::Shutdown() {
    if (initialized_) {
        NuiSkeletonTrackingDisable();
        NuiShutdown();
    }
    initialized_ = false;
    colorStream_ = 0;
}
bool KinectNui::Poll(MocapFrame& out) {
    if (!initialized_) return false;
    NUI_SKELETON_FRAME frame;
    ZeroMemory(&frame, sizeof(frame));
    HRESULT hr = NuiSkeletonGetNextFrame(0, &frame);
    if (FAILED(hr)) return false;
    for (int s = 0; s < NUI_SKELETON_COUNT; ++s) {
        const NUI_SKELETON_DATA& sk = frame.SkeletonData[s];
        if (sk.eTrackingState != NUI_SKELETON_TRACKED) continue;
        out.milliseconds = GetTickCount() - startTick_;
        out.trackingId = sk.dwTrackingID;
        for (unsigned int j = 0; j < MOCAP_JOINT_COUNT; ++j) {
            // Read components directly: some Xbox 360 XDK drops expose the
            // skeleton vector as an anonymous/SDK-private vector type.
            out.joints[j].x = sk.SkeletonPositions[j].x;
            out.joints[j].y = sk.SkeletonPositions[j].y;
            out.joints[j].z = sk.SkeletonPositions[j].z;
            out.joints[j].tracked =
                sk.eSkeletonPositionTrackingState[j] == NUI_SKELETON_POSITION_TRACKED ? 1 : 0;
            out.joints[j].pad[0] = out.joints[j].pad[1] = out.joints[j].pad[2] = 0;
        }
        return true;
    }
    return false;
}
bool KinectNui::PollColor(BYTE* destination, unsigned int destinationPitch) {
    if (!initialized_ || !colorStream_ || !destination || destinationPitch < COLOR_WIDTH * 4)
        return false;
    // The Xbox NUI flat API returns a pointer to an immutable frame descriptor.
    const NUI_IMAGE_FRAME* imageFrame = 0;
    HRESULT hr = NuiImageStreamGetNextFrame(colorStream_, 0, &imageFrame);
    if (FAILED(hr) || !imageFrame) return false;

    bool copied = false;
    // Xbox 360's D3DTexture::LockRect requires the Direct3D lock structure.
    D3DLOCKED_RECT locked;
    ZeroMemory(&locked, sizeof(locked));
    if (imageFrame->pFrameTexture &&
        SUCCEEDED(imageFrame->pFrameTexture->LockRect(0, &locked, 0, 0)) &&
        locked.pBits && locked.Pitch >= (INT)(COLOR_WIDTH * 4)) {
        const BYTE* source = (const BYTE*)locked.pBits;
        for (unsigned int y = 0; y < COLOR_HEIGHT; ++y) {
            BYTE* row = destination + y * destinationPitch;
            memcpy(row, source + y * locked.Pitch, COLOR_WIDTH * 4);
            // NUI color pixels are RGBX/BGRX on some XDK builds. Force
            // opaque alpha so D3D alpha blending cannot hide the image.
            for (unsigned int x = 0; x < COLOR_WIDTH; ++x)
                row[x * 4 + 3] = 0xFF;
        }
        copied = true;
        imageFrame->pFrameTexture->UnlockRect(0);
    }
    NuiImageStreamReleaseFrame(colorStream_, imageFrame);
    return copied;
}
const char* KinectNui::Status() const { return status_; }
