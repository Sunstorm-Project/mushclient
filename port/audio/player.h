// Frame-owned audio used by world.Sound and trigger sounds.
#pragma once
#include <memory>
class FrameSound {
    struct State;
    std::unique_ptr<State> state;
public:
    FrameSound();
    ~FrameSound();
    bool play(const char *path);
    void cancel();
    void reap();
};
