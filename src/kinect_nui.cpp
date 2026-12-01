#include "kinect_nui.h"
#include <nuiapi.h>
#include <stdio.h>
#include <string.h>

static const unsigned int COLOR_WIDTH = 640;
static const unsigned int COLOR_HEIGHT = 480;

KinectNui::KinectNui()
    : initialized_(false), startTick_(0), colorStream_(0),
      depthStream_(0), frameEndEvent_(0) {
    strcpy(status_, "Kinect not initialized");
}
bool KinectNui::Initialize() {
    // The Xbox 360 XDK samples create a frame-end event before initializing
    // NUI, then register it so the Natural Input worker can signal completed
    // sensor processing.
    frameEndEvent_ = CreateEvent(NULL, FALSE, FALSE, "NuiFrameEndEvent");
    if (!frameEndEvent_) {
        strcpy(status_, "CreateEvent failed for NUI");
        return false;
    }

    // Kinect skeleton tracking is depth-driven. Initialize the depth/player
    // index subsystem as well as color and skeleton, matching the XDK samples.
    const DWORD nuiFlags =
        NUI_INITIALIZE_FLAG_USES_COLOR |
        NUI_INITIALIZE_FLAG_USES_SKELETON |
        NUI_INITIALIZE_FLAG_USES_DEPTH_AND_PLAYER_INDEX;
    HRESULT hr = NuiInitialize(nuiFlags, NUI_INITIALIZE_DEFAULT_HARDWARE_THREAD);
    if (FAILED(hr)) {
        sprintf(status_, "NuiInitialize failed: 0x%08lx", (unsigned long)hr);
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
        return false;
    }

    hr = NuiSetFrameEndEvent(frameEndEvent_, 0);
    if (FAILED(hr)) {
        sprintf(status_, "NuiSetFrameEndEvent failed: 0x%08lx", (unsigned long)hr);
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
        return false;
    }

    hr = NuiSkeletonTrackingEnable(0, 0);
    if (FAILED(hr)) {
        sprintf(status_, "Skeleton tracking failed: 0x%08lx", (unsigned long)hr);
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
        return false;
    }

    hr = NuiImageStreamOpen(NUI_IMAGE_TYPE_COLOR,
                           NUI_IMAGE_RESOLUTION_640x480,
                           0, 2, 0, &colorStream_);
    if (FAILED(hr)) {
        sprintf(status_, "Color stream failed: 0x%08lx", (unsigned long)hr);
        NuiSkeletonTrackingDisable();
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
        return false;
    }

    // Open the depth/player-index stream too. The Kinect skeleton engine uses
    // depth data even though this app only displays the RGB camera and joints.
    hr = NuiImageStreamOpen(NUI_IMAGE_TYPE_DEPTH_AND_PLAYER_INDEX,
                           NUI_IMAGE_RESOLUTION_320x240,
                           0, 2, 0, &depthStream_);
    if (FAILED(hr)) {
        sprintf(status_, "Depth stream failed: 0x%08lx", (unsigned long)hr);
        NuiSkeletonTrackingDisable();
        NuiShutdown();
        colorStream_ = 0;
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
        return false;
    }

    initialized_ = true;
    startTick_ = GetTickCount();
    strcpy(status_, "Kinect color, depth + skeleton active");
    return true;
}
void KinectNui::Shutdown() {
    if (initialized_) {
        NuiSkeletonTrackingDisable();
        NuiShutdown();
    }
    if (frameEndEvent_) {
        CloseHandle(frameEndEvent_);
        frameEndEvent_ = 0;
    }
    initialized_ = false;
    colorStream_ = 0;
    depthStream_ = 0;
}
bool KinectNui::Poll(MocapFrame& out) {
    if (!initialized_) return false;

    // NUI's frame-end event is the synchronization point for the sensor's
    // color, depth and skeleton workers. Polling the streams immediately
    // after the previous game-loop iteration can otherwise return no RGB
    // frame even while skeleton tracking is active.
    if (frameEndEvent_) {
        DWORD waitResult = WaitForSingleObject(frameEndEvent_, NUI_FRAME_END_TIMEOUT_DEFAULT);
        if (waitResult != WAIT_OBJECT_0) return false;
    }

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
