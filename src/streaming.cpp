#include "streaming.h"
#include <stdio.h>
#include <string.h>

static const char* STREAM_PC_IP = "10.10.20.113";
static const unsigned short DEFAULT_STREAM_PORT = 27960;
static const unsigned int STREAM_PACKET_SIZE = 20 + MOCAP_JOINT_COUNT * 13;

static void PutU32(BYTE* out, unsigned int value) {
    out[0] = (BYTE)((value >> 24) & 0xFF);
    out[1] = (BYTE)((value >> 16) & 0xFF);
    out[2] = (BYTE)((value >> 8) & 0xFF);
    out[3] = (BYTE)(value & 0xFF);
}

static void PutFloat(BYTE* out, float value) {
    union FloatBits { float f; unsigned int u; } bits;
    bits.f = value;
    PutU32(out, bits.u);
}

LiveStreamer::LiveStreamer()
    : socket_(INVALID_SOCKET), xnetStarted_(false),
      winsockStarted_(false), active_(false) {
    ZeroMemory(&destination_, sizeof(destination_));
    strcpy(status_, "UDP stream -> 10.10.20.113:27960");
}

bool LiveStreamer::Start() {
    // Fixed destination for this installation: no config file or SD/USB
    // sidecar is required. The Windows receiver listens on UDP 27960.
    XNetStartupParams params;
    ZeroMemory(&params, sizeof(params));
    params.cfgSizeOfStruct = sizeof(params);
    params.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    INT result = XNetStartup(&params);
    if (result != NO_ERROR) {
        sprintf(status_, "XNetStartup failed: %d", result);
        return false;
    }
    xnetStarted_ = true;

    WSADATA wsa;
    ZeroMemory(&wsa, sizeof(wsa));
    result = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (result != NO_ERROR) {
        sprintf(status_, "WSAStartup failed: %d", result);
        Stop();
        return false;
    }
    winsockStarted_ = true;

    socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ == INVALID_SOCKET) {
        sprintf(status_, "UDP socket failed: %d", WSAGetLastError());
        Stop();
        return false;
    }

    BOOL unencrypted = TRUE;
    // XDK homebrew commonly needs these socket flags on RGH/JTAG consoles
    // so local UDP packets are not wrapped in Xbox network encryption.
    setsockopt(socket_, SOL_SOCKET, 0x5801, (const char*)&unencrypted, sizeof(unencrypted));
    setsockopt(socket_, SOL_SOCKET, 0x5802, (const char*)&unencrypted, sizeof(unencrypted));

    destination_.sin_family = AF_INET;
    destination_.sin_addr.s_addr = inet_addr(STREAM_PC_IP);
    destination_.sin_port = htons(DEFAULT_STREAM_PORT);
    if (destination_.sin_addr.s_addr == INADDR_NONE) {
        strcpy(status_, "Built-in streaming IPv4 address is invalid");
        Stop();
        return false;
    }

    active_ = true;
    sprintf(status_, "UDP stream -> %s:%u", STREAM_PC_IP, (unsigned int)DEFAULT_STREAM_PORT);
    return true;
}

void LiveStreamer::Stop() {
    active_ = false;
    if (socket_ != INVALID_SOCKET) {
        closesocket(socket_);
        socket_ = INVALID_SOCKET;
    }
    if (winsockStarted_) {
        WSACleanup();
        winsockStarted_ = false;
    }
    if (xnetStarted_) {
        XNetCleanup();
        xnetStarted_ = false;
    }
}

bool LiveStreamer::Send(const MocapFrame& frame) {
    if (!active_ || socket_ == INVALID_SOCKET) return false;

    BYTE packet[STREAM_PACKET_SIZE];
    packet[0] = 'X'; packet[1] = '3'; packet[2] = 'L'; packet[3] = 'S';
    PutU32(packet + 4, 1); // wire protocol version
    PutU32(packet + 8, frame.milliseconds);
    PutU32(packet + 12, frame.trackingId);
    PutU32(packet + 16, MOCAP_JOINT_COUNT);

    unsigned int offset = 20;
    for (unsigned int i = 0; i < MOCAP_JOINT_COUNT; ++i) {
        PutFloat(packet + offset, frame.joints[i].x); offset += 4;
        PutFloat(packet + offset, frame.joints[i].y); offset += 4;
        PutFloat(packet + offset, frame.joints[i].z); offset += 4;
        packet[offset++] = frame.joints[i].tracked ? 1 : 0;
    }

    int sent = sendto(socket_, (const char*)packet, sizeof(packet), 0,
        (const sockaddr*)&destination_, sizeof(destination_));
    if (sent == SOCKET_ERROR) {
        sprintf(status_, "UDP send failed: %d", WSAGetLastError());
        return false;
    }
    return true;
}

bool LiveStreamer::IsActive() const { return active_; }
const char* LiveStreamer::Status() const { return status_; }
