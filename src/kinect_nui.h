#pragma once
#include "mocap.h"

class KinectNui {
public:
    KinectNui();
    bool Initialize();
    void Shutdown();
    bool Poll(MocapFrame& outFrame);
    const char* Status() const;
private:
    bool initialized_;
    unsigned int startTick_;
    char status_[96];
};
