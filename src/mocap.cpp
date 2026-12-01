#include "mocap.h"
#include <stdio.h>
#include <string.h>

#pragma pack(push, 1)
struct TakeHeaderV1 {
    char magic[8];
    unsigned int version, frameCount, jointCount;
};
struct TakeHeaderV2 {
    char magic[8];
    unsigned int version, frameCount, jointCount;
    unsigned int coordinateSystem;
    unsigned int units;
    unsigned int jointLayout;
    unsigned int reserved;
};
#pragma pack(pop)

static const unsigned int MOCAP_COORDINATES_KINECT_CAMERA_SPACE = 1;
static const unsigned int MOCAP_UNITS_METRES = 1;
static const unsigned int MOCAP_JOINT_LAYOUT_KINECT_V1 = 1;

MocapTake::MocapTake() {}
void MocapTake::Clear() { frames_.clear(); }

bool MocapTake::Append(const MocapFrame& frame) {
    if (frames_.size() >= MOCAP_MAX_FRAMES) return false;
    frames_.push_back(frame);
    return true;
}

bool MocapTake::Save(const char* path) const {
    FILE* f = fopen(path, "wb");
    if (!f) return false;

    TakeHeaderV2 h = {
        {'X','3','6','M','O','C','A','P'},
        2,
        (unsigned int)frames_.size(),
        MOCAP_JOINT_COUNT,
        MOCAP_COORDINATES_KINECT_CAMERA_SPACE,
        MOCAP_UNITS_METRES,
        MOCAP_JOINT_LAYOUT_KINECT_V1,
        0
    };
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1;
    if (ok && !frames_.empty())
        ok = fwrite(&frames_[0], sizeof(MocapFrame), frames_.size(), f) == frames_.size();
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    return ok;
}

bool MocapTake::Load(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    TakeHeaderV1 base;
    bool ok = fread(&base, sizeof(base), 1, f) == 1 &&
        memcmp(base.magic, "X36MOCAP", 8) == 0 &&
        base.jointCount == MOCAP_JOINT_COUNT &&
        base.frameCount > 0 && base.frameCount <= MOCAP_MAX_FRAMES;

    unsigned int version = ok ? base.version : 0;
    if (ok && version == 2) {
        // Read the metadata tail. Version 2 explicitly identifies XYZ values
        // as Kinect camera-space metres and fixes the 20-joint index order.
        unsigned int metadata[4];
        ok = fread(metadata, sizeof(unsigned int), 4, f) == 4 &&
            metadata[0] == MOCAP_COORDINATES_KINECT_CAMERA_SPACE &&
            metadata[1] == MOCAP_UNITS_METRES &&
            metadata[2] == MOCAP_JOINT_LAYOUT_KINECT_V1;
    } else if (ok && version != 1) {
        ok = false;
    }

    frames_.clear();
    if (ok) {
        frames_.resize(base.frameCount);
        if (fread(&frames_[0], sizeof(MocapFrame), base.frameCount, f) != base.frameCount)
            ok = false;
    }
    fclose(f);
    if (!ok) frames_.clear();
    return ok;
}

const MocapFrame* MocapTake::At(unsigned int i) const {
    return i < frames_.size() ? &frames_[i] : 0;
}
unsigned int MocapTake::Count() const { return (unsigned int)frames_.size(); }

Recorder::Recorder() : recording_(false), hasFirstFrame_(false), firstFrameTick_(0) {}
void Recorder::Toggle() { if (recording_) recording_ = false; else Start(); }
void Recorder::Start() {
    recording_ = true;
    hasFirstFrame_ = false;
    firstFrameTick_ = 0;
    take_.Clear();
}
bool Recorder::StopAndSave(const char* path) {
    recording_ = false;
    return take_.Count() && take_.Save(path);
}
void Recorder::Push(const MocapFrame& input) {
    if (!recording_) return;
    MocapFrame frame = input;
    if (!hasFirstFrame_) {
        firstFrameTick_ = input.milliseconds;
        hasFirstFrame_ = true;
    }
    frame.milliseconds = input.milliseconds - firstFrameTick_;
    take_.Append(frame);
}
bool Recorder::IsRecording() const { return recording_; }
const MocapTake& Recorder::Take() const { return take_; }

Playback::Playback() : take_(0), cursorMs_(0), index_(0), playing_(false) {}
void Playback::Start(const MocapTake* t) {
    take_ = t; cursorMs_ = 0; index_ = 0;
    playing_ = t && t->Count() > 0;
}
void Playback::Stop() { playing_ = false; cursorMs_ = 0; index_ = 0; }
void Playback::Update(unsigned int dt) {
    if (!playing_ || !take_) return;
    cursorMs_ += dt;
    while (index_ + 1 < take_->Count()) {
        const MocapFrame* next = take_->At(index_ + 1);
        if (!next || next->milliseconds > cursorMs_) break;
        ++index_;
    }
    if (index_ + 1 >= take_->Count()) playing_ = false;
}
const MocapFrame* Playback::Current() const {
    return take_ ? take_->At(index_) : 0;
}
bool Playback::IsPlaying() const { return playing_; }
