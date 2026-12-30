#include "GameApplication.h"

int main()
{
    GameApplication application;

    if (!application.initialize())
        return 1;

    application.run();
    application.shutdown();

    return 0;
}