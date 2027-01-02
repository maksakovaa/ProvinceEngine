#include "../../Engine/Gameplay/Events/EventManager.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main()
{
    EventRegistry registry;
    EventManager manager(registry);

    // Unknown IDs must be rejected without requiring or touching a game context.
    // Actual dispatch is exercised by integration tests using registered game events.
    struct ContextUnavailable {};

    require(
        manager.execute("missing", *static_cast<GameContext*>(nullptr))
            == EventExecutionStatus::NotFound,
        "unknown event returns NotFound");

    std::cout << "All EventManager tests passed\n";
    return EXIT_SUCCESS;
}
