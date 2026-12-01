#include "kinect_nui.h"
#include <nuiapi.h>
#include <stdio.h>
#include <string.h>

static const unsigned int COLOR_WIDTH = 640;
static const unsigned int COLOR_HEIGHT = 480;

KinectNui::KinectNui()
    : initialized_(false), startTick_(0), colorStream_(0),
      depthStream_(0), frameEndEvent_(0), colorFrameEvent_(0) {
    strcpy(status_, "Kinect not initialized");
}

bool KinectNui::Initialize() {
    // Use a dedicated event for RGB frames. A frame-end event is for the NUI
    // processing cycle and is not a substitute for the color stream's event.
    frameEndEvent_ = CreateEvent(NULL, FALSE, FALSE, "NuiFrameEndEvent");
    colorFrameEvent_ = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (!frameEndEvent_ || !colorFrameEvent_) {
        strcpy(status_, "CreateEvent failed for NUI streams");
        if (frameEndEvent_) CloseHandle(frameEndEvent_);
        if (colorFrameEvent_) CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        return false;
    }

    const DWORD nuiFlags =
        NUI_INITIALIZE_FLAG_USES_COLOR |
        NUI_INITIALIZE_FLAG_USES_SKELETON |
        NUI_INITIALIZE_FLAG_USES_DEPTH_AND_PLAYER_INDEX;
    HRESULT hr = NuiInitialize(nuiFlags, NUI_INITIALIZE_DEFAULT_HARDWARE_THREAD);
    if (FAILED(hr)) {
        sprintf(status_, "NuiInitialize failed: 0x%08lx", (unsigned long)hr);
        CloseHandle(frameEndEvent_);
        CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        return false;
    }

    hr = NuiSetFrameEndEvent(frameEndEvent_, 0);
    if (FAILED(hr)) {
        sprintf(status_, "NuiSetFrameEndEvent failed: 0x%08lx", (unsigned long)hr);
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        return false;
    }

    hr = NuiSkeletonTrackingEnable(0, 0);
    if (FAILED(hr)) {
        sprintf(status_, "Skeleton tracking failed: 0x%08lx", (unsigned long)hr);
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        return false;
    }

    hr = NuiImageStreamOpen(NUI_IMAGE_TYPE_COLOR,
                           NUI_IMAGE_RESOLUTION_640x480,
                           0, 2, colorFrameEvent_, &colorStream_);
    if (FAILED(hr)) {
        sprintf(status_, "Color stream open failed: 0x%08lx", (unsigned long)hr);
        NuiSkeletonTrackingDisable();
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        colorStream_ = 0;
        return false;
    }

    hr = NuiImageStreamOpen(NUI_IMAGE_TYPE_DEPTH_AND_PLAYER_INDEX,
                           NUI_IMAGE_RESOLUTION_320x240,
                           0, 2, 0, &depthStream_);
    if (FAILED(hr)) {
        sprintf(status_, "Depth stream open failed: 0x%08lx", (unsigned long)hr);
        NuiSkeletonTrackingDisable();
        NuiShutdown();
        CloseHandle(frameEndEvent_);
        CloseHandle(colorFrameEvent_);
        frameEndEvent_ = colorFrameEvent_ = 0;
        colorStream_ = depthStream_ = 0;
        return false;
    }

    initialized_ = true;
    startTick_ = GetTickCount();
    strcpy(status_, "Kinect RGB event, depth + 3D skeleton active");
    return true;
}

void KinectNui::Shutdown() {
    if (initialized_) {
        NuiSkeletonTrackingDisable();
        NuiShutdown();
    }
    if (frameEndEvent_) CloseHandle(frameEndEvent_);
    if (colorFrameEvent_) CloseHandle(colorFrameEvent_);
    frameEndEvent_ = colorFrameEvent_ = 0;
    initialized_ = false;
    colorStream_ = depthStream_ = 0;
}

bool KinectNui::Poll(MocapFrame& out) {
    if (!initialized_) return false;

    if (frameEndEvent_) {
        DWORD waitResult = WaitForSingleObject(frameEndEvent_, 100);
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
            // NUI_SKELETON_POSITION values are camera-space XYZ in metres.
            // Preserve all three coordinates even when a joint is inferred.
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
    if (!initialized_ || !colorStream_ || !destination ||
        destinationPitch < COLOR_WIDTH * 4 || !colorFrameEvent_)
        return false;

    // Wait for the color stream's own event, not just the global NUI
    // frame-end signal. The stream event is signaled when an RGB frame exists.
    if (WaitForSingleObject(colorFrameEvent_, 0) != WAIT_OBJECT_0) {
        strcpy(status_, "Waiting for RGB color-frame event");
        return false;
    }

    const NUI_IMAGE_FRAME* imageFrame = 0;
    HRESULT hr = NuiImageStreamGetNextFrame(colorStream_, 0, &imageFrame);
    if (FAILED(hr) || !imageFrame) {
        sprintf(status_, "RGB GetNextFrame: 0x%08lx", (unsigned long)hr);
        return false;
    }

    bool copied = false;
    D3DLOCKED_RECT locked;
    ZeroMemory(&locked, sizeof(locked));
    if (!imageFrame->pFrameTexture) {
        strcpy(status_, "RGB frame has no texture");
    } else {
        hr = imageFrame->pFrameTexture->LockRect(0, &locked, 0, 0);
        if (FAILED(hr)) {
            sprintf(status_, "RGB LockRect: 0x%08lx", (unsigned long)hr);
        } else if (!locked.pBits || locked.Pitch < (INT)(COLOR_WIDTH * 4)) {
            sprintf(status_, "RGB bad pitch: %ld", (long)locked.Pitch);
            imageFrame->pFrameTexture->UnlockRect(0);
        } else {
            const BYTE* source = (const BYTE*)locked.pBits;
            for (unsigned int y = 0; y < COLOR_HEIGHT; ++y) {
                BYTE* row = destination + y * destinationPitch;
                memcpy(row, source + y * locked.Pitch, COLOR_WIDTH * 4);
                // Kinect color pixels are BGRA/RGBX; make alpha opaque.
                row[3] = 0xFF;
                for (unsigned int x = 1; x < COLOR_WIDTH; ++x)
                    row[x * 4 + 3] = 0xFF;
            }
            imageFrame->pFrameTexture->UnlockRect(0);
            copied = true;
            strcpy(status_, "RGB frames streaming");
        }
    }

    NuiImageStreamReleaseFrame(colorStream_, imageFrame);
    return copied;
}

const char* KinectNui::Status() const { return status_; }
