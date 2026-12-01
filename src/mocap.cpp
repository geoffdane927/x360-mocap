#include "mocap.h"
#include <stdio.h>
#include <string.h>

#pragma pack(push, 1)
struct TakeHeader { char magic[8]; unsigned int version, frameCount, jointCount; };
#pragma pack(pop)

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
    TakeHeader h = {{'X','3','6','M','O','C','A','P'}, 1,
                    (unsigned int)frames_.size(), MOCAP_JOINT_COUNT};
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1;
    if (ok && !frames_.empty())
        ok = fwrite(&frames_[0], sizeof(MocapFrame), frames_.size(), f) == frames_.size();
    if (fclose(f) != 0) ok = false;
    return ok;
}
bool MocapTake::Load(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    TakeHeader h;
    bool ok = fread(&h, sizeof(h), 1, f) == 1 &&
        memcmp(h.magic, "X36MOCAP", 8) == 0 && h.version == 1 &&
        h.jointCount == MOCAP_JOINT_COUNT && h.frameCount > 0 &&
        h.frameCount <= MOCAP_MAX_FRAMES;
    frames_.clear();
    if (ok) {
        frames_.resize(h.frameCount);
        if (fread(&frames_[0], sizeof(MocapFrame), h.frameCount, f) != h.frameCount)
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
