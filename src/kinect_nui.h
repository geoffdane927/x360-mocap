#pragma once
#include "mocap.h"
#include <xtl.h>

class KinectNui {
public:
    KinectNui();
    bool Initialize();
    void Shutdown();
    bool Poll(MocapFrame& outFrame);
    bool PollColor(BYTE* destination, unsigned int destinationPitch);
    const char* Status() const;
private:
    bool initialized_;
    unsigned int startTick_;
    HANDLE colorStream_;
    HANDLE depthStream_;
    HANDLE frameEndEvent_;
    HANDLE colorFrameEvent_;
    char status_[96];
};
