#pragma once

#include <functional>

class GameLoop
{
public:
    struct Callbacks
    {
        std::function<void()> processEvents;
        std::function<void(double)> update;
        std::function<void()> render;
    };

    explicit GameLoop(unsigned int targetFps = 60);

    GameLoop(const GameLoop&) = delete;
    GameLoop& operator=(const GameLoop&) = delete;

    void run(const Callbacks& callbacks);
    void stop() noexcept;

    bool isRunning() const noexcept;

    void setTargetFps(unsigned int fps) noexcept;
    unsigned int targetFps() const noexcept;

private:
    unsigned int m_targetFps = 60;
    bool m_running = false;
};
