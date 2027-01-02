#include "Engine/Gameplay/Services/GameServiceManager.h"

#include <cstdlib>
#include <iostream>

int main()
{
    GameServiceRegistry registry;
    GameServiceManager manager(registry);

    if (manager.contains("missing"))
    {
        std::cerr << "FAILED: unknown service is not registered\\n";
        return EXIT_FAILURE;
    }

    std::cout << "All GameServiceManager tests passed\\n";
    return EXIT_SUCCESS;
}
