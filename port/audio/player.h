// Frame-owned audio used by world.Sound and trigger sounds.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "buffers.h"
class FrameSound {
    struct Bank;
    struct State;
    std::unique_ptr<State> state;
public:
    FrameSound();
    ~FrameSound();
    bool play(const char *path,int volume=100,int plays=1,int stream=-1,int priority=-1,int continuation=-1,const std::vector<std::string> &alternatives={});
    void stopStream(bool music);
    void cancel();
    void configureMidi(const std::string &setupFile);
    const std::string &midiError() const;
    void reap();
    bool hasRepeats() const;
    std::unique_ptr<SoundBuffers> createBank();
    void setFocused(bool);
};
