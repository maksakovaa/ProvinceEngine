#include "GameApplication.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

int main(int argc, char* argv[])
{
    std::filesystem::path saveDirectory;

    if (argc == 3 && std::string_view(argv[1]) == "--save-dir")
    {
        saveDirectory = argv[2];
    }
    else if (argc != 1)
    {
        std::cerr << "Usage: ProvinceEngine [--save-dir <path>]\\n";
        return 2;
    }
    else
    {
        char* preferencePath = SDL_GetPrefPath("Province", "ProvinceEngine");
        if (preferencePath == nullptr)
        {
            std::cerr << "Could not determine the user save directory: "
                      << SDL_GetError() << '\\n';
            return 1;
        }

        saveDirectory = preferencePath;
        SDL_free(preferencePath);
    }

    GameApplication application(std::move(saveDirectory));

    if (!application.initialize())
        return 1;

    application.run();
    application.shutdown();

    return 0;
}
