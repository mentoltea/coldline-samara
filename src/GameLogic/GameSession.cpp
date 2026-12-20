#include "GameSession.h"

GameSession::~GameSession() {
    stop();
}

void GameSession::start() {
    if (running()) return;
    stopRequested = false;
    gamestate.pause = false;
    readInput();
    frames.resetLayout();
    frames.publish(gamestate, 0);
    worker = std::thread(&GameSession::run, this);
}

void GameSession::stop() {
    stopRequested = true;
    if (worker.joinable()) worker.join();
}

bool GameSession::running() const {
    return worker.joinable();
}

void GameSession::readInput() {
    GameInput next;
    if (IsKeyDown(KEY_A)) next.move.x = -4;
    else if (IsKeyDown(KEY_D)) next.move.x = 4;
    if (IsKeyDown(KEY_W)) next.move.y = -4;
    else if (IsKeyDown(KEY_S)) next.move.y = 4;
    if (IsKeyDown(KEY_LEFT_SHIFT)) next.move = next.move * 1.5f;
    next.mouse = GetMousePosition();
    next.pick = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    next.use = IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    const std::lock_guard<std::mutex> lock(inputMutex);
    input = next;
}

void GameSession::handleWindowControls() {
    const bool pause = IsKeyPressed(KEY_ESCAPE);
    const bool resize = IsWindowResized() || IsKeyPressed(KEY_F11);
    const bool invisible = IsKeyPressed(KEY_I);
    const bool showNav = IsKeyPressed(KEY_P);
    if (!pause && !resize && !invisible && !showNav) return;

    const int width = GetScreenWidth(), height = GetScreenHeight();
    const std::lock_guard<std::mutex> lock(stateMutex);
    if (pause) gamestate.pause = !gamestate.pause;
    if (resize) {
        gamestate.WinXf = gamestate.WinX = width;
        gamestate.WinYf = gamestate.WinY = height;
    }
    if (invisible) gamestate.currentLevel.cheats.invisible = !gamestate.currentLevel.cheats.invisible;
    if (showNav) gamestate.currentLevel.cheats.see_MP = !gamestate.currentLevel.cheats.see_MP;
    frames.publish(gamestate, 0);
}

const SceneSnapshot& GameSession::draw() {
    const auto& scene = frames.acquireLatest();
    renderer.draw(scene);
    return scene;
}

void GameSession::run() {
    using Clock = std::chrono::steady_clock;
    const auto interval = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / TICK));
    auto nextTick = Clock::now();
    while (!stopRequested) {
        GameInput tickInput;
        {
            const std::lock_guard<std::mutex> lock(inputMutex);
            tickInput = input;
        }
        {
            const std::lock_guard<std::mutex> lock(stateMutex);
            if (!stopRequested && !gamestate.pause) {
                const auto start = Clock::now();
                update(tickInput);
                const double updateMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                frames.publish(gamestate, updateMs);
            }
        }

        nextTick += interval;
        const auto now = Clock::now();
        // Skip missed deadlines after a stall to avoid a burst of ticks.
        if (nextTick < now) nextTick = now;
        std::this_thread::sleep_until(nextTick);
    }
}
