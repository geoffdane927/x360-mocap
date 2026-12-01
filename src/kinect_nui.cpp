#include "kinect_nui.h"
#include <nuiapi.h>
#include <stdio.h>
#include <string.h>

KinectNui::KinectNui() : initialized_(false), startTick_(0) {
    strcpy(status_, "Kinect not initialized");
}
bool KinectNui::Initialize() {
    HRESULT hr = NuiInitialize(NUI_INITIALIZE_FLAG_USES_SKELETON);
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
    initialized_ = true;
    startTick_ = GetTickCount();
    strcpy(status_, "Kinect skeleton tracking active");
    return true;
}
void KinectNui::Shutdown() {
    if (initialized_) {
        NuiSkeletonTrackingDisable();
        NuiShutdown();
    }
    initialized_ = false;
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
            const Vector4& p = sk.SkeletonPositions[j];
            out.joints[j].x = p.x;
            out.joints[j].y = p.y;
            out.joints[j].z = p.z;
            out.joints[j].tracked =
                sk.eSkeletonPositionTrackingState[j] == NUI_SKELETON_POSITION_TRACKED ? 1 : 0;
            out.joints[j].pad[0] = out.joints[j].pad[1] = out.joints[j].pad[2] = 0;
        }
        return true;
    }
    return false;
}
const char* KinectNui::Status() const { return status_; }
