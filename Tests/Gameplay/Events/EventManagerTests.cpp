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

    require(!manager.contains("missing"), "unknown event is not registered");

    std::cout << "All EventManager tests passed\n";
    return EXIT_SUCCESS;
}
