#pragma once

#include "game.h"
#include "Rendering/SceneRenderer.h"

#include <atomic>

class GameSession {
public:
    ~GameSession();
    void start();
    void stop();
    bool running() const;
    void readInput();
    void handleWindowControls();
    const SceneSnapshot& draw();

private:
    void run();

    std::mutex stateMutex;
    std::mutex inputMutex;
    GameInput input;
    std::atomic<bool> stopRequested{false};
    std::thread worker;
    SceneFrames frames;
    SceneRenderer renderer;
};
