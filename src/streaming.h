#pragma once
#include "mocap.h"
#include <xtl.h>
#include <winsockx.h>

class LiveStreamer {
public:
    LiveStreamer();
    bool Start();
    void Stop();
    bool Send(const MocapFrame& frame);
    bool IsActive() const;
    const char* Status() const;
private:
    SOCKET socket_;
    sockaddr_in destination_;
    bool xnetStarted_;
    bool winsockStarted_;
    bool active_;
    char status_[96];
};
