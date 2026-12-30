    #include "GameLoop.h"

    #include <algorithm>
    #include <chrono>
    #include <thread>

    namespace
    {
    // Не передаём игровым системам чрезмерно большой deltaTime после
    // долгой паузы, отладки или перемещения окна.
    constexpr double MaxDeltaTime = 0.25;
    }

    GameLoop::GameLoop(unsigned int targetFps)
    {
        setTargetFps(targetFps);
    }

    void GameLoop::run(const Callbacks& callbacks)
    {
        if (m_running)
            return;

        using Clock = std::chrono::steady_clock;
        using Seconds = std::chrono::duration<double>;

        m_running = true;

        // Гарантируем сброс состояния даже при исключении из callback.
        struct RunningReset
        {
            bool& running;
            ~RunningReset() { running = false; }
        } runningReset{m_running};

        auto previousFrameStart = Clock::now();

        while (m_running)
        {
            const auto frameStart = Clock::now();
            const Seconds elapsed = frameStart - previousFrameStart;
            previousFrameStart = frameStart;

            const double deltaTime = std::clamp(
                elapsed.count(),
                0.0,
                MaxDeltaTime
            );

            if (callbacks.processEvents)
                callbacks.processEvents();

            if (!m_running)
                break;

            if (callbacks.update)
                callbacks.update(deltaTime);

            if (!m_running)
                break;

            if (callbacks.render)
                callbacks.render();

            // Пересчитываем длительность кадра каждый раз: изменение
            // targetFps во время работы цикла применяется со следующего кадра.
            const auto frameDuration = std::chrono::duration_cast<Clock::duration>(
                Seconds(1.0 / static_cast<double>(m_targetFps))
            );

            std::this_thread::sleep_until(frameStart + frameDuration);
        }
    }

    void GameLoop::stop() noexcept
    {
        m_running = false;
    }

    bool GameLoop::isRunning() const noexcept
    {
        return m_running;
    }

    void GameLoop::setTargetFps(unsigned int fps) noexcept
    {
        m_targetFps = std::max(1u, fps);
    }

    unsigned int GameLoop::targetFps() const noexcept
    {
        return m_targetFps;
    }
