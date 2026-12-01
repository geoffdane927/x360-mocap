#pragma once
#include <xtl.h>
#include <vector>

static const unsigned int MOCAP_JOINT_COUNT = 20;
static const unsigned int MOCAP_MAX_FRAMES = 18000;

enum JointId {
    HipCenter, Spine, ShoulderCenter, Head,
    ShoulderLeft, ElbowLeft, WristLeft, HandLeft,
    ShoulderRight, ElbowRight, WristRight, HandRight,
    HipLeft, KneeLeft, AnkleLeft, FootLeft,
    HipRight, KneeRight, AnkleRight, FootRight
};

struct JointSample {
    float x, y, z;
    unsigned char tracked;
    unsigned char pad[3];
};
struct MocapFrame {
    unsigned int milliseconds;
    unsigned int trackingId;
    JointSample joints[MOCAP_JOINT_COUNT];
};

class MocapTake {
public:
    MocapTake();
    void Clear();
    bool Append(const MocapFrame& frame);
    bool Save(const char* path) const;
    bool Load(const char* path);
    const MocapFrame* At(unsigned int index) const;
    unsigned int Count() const;
private:
    std::vector<MocapFrame> frames_;
};
class Recorder {
public:
    Recorder();
    void Toggle();
    void Start();
    bool StopAndSave(const char* path);
    void Push(const MocapFrame& frame);
    bool IsRecording() const;
    const MocapTake& Take() const;
private:
    bool recording_;
    bool hasFirstFrame_;
    unsigned int firstFrameTick_;
    MocapTake take_;
};
class Playback {
public:
    Playback();
    void Start(const MocapTake* take);
    void Stop();
    void Update(unsigned int elapsedMs);
    const MocapFrame* Current() const;
    bool IsPlaying() const;
private:
    const MocapTake* take_;
    unsigned int cursorMs_;
    unsigned int index_;
    bool playing_;
};
