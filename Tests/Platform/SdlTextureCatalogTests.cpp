#include "../../Engine/Platform/SDL/SdlTextureCatalog.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testBuildsAtlasPath()
{
    const auto path = SdlTextureCatalog::assetPath(
        "Game/Content/Images/CharacterStatuses", "dress_swimsuit");
    require(path.has_value(), "valid icon ID resolves");
    require(path->generic_string()
                == "Game/Content/Images/CharacterStatuses/character_statuses.png",
            "icon ID resolves to the shared PNG atlas path");
}

void testResolvesAtlasTiles()\n{\n    const auto swimsuit = SdlTextureCatalog::sourceBounds("dress_swimsuit");\n    require(swimsuit.has_value(), "known status icon has an atlas tile");\n    require(swimsuit->x == 32 && swimsuit->y == 64\n                && swimsuit->w == 32 && swimsuit->h == 32,\n            "swimsuit icon maps to its expected atlas cell");\n    require(!SdlTextureCatalog::sourceBounds("missing_icon"),\n            "unknown status icon has no atlas tile");\n}\n\nvoid testRejectsPathTraversalAndUnsupportedCharacters()
{
    require(!SdlTextureCatalog::assetPath("icons", "../secret"),
            "path traversal is rejected");
    require(!SdlTextureCatalog::assetPath("icons", "folder/icon"),
            "path separators are rejected");
    require(!SdlTextureCatalog::assetPath("icons", ""),
            "empty icon IDs are rejected");
}

void testLoadsAndCachesAtlasTextures()
{
    SDL_Surface* target = SDL_CreateSurface(128, 96, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "software renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "software renderer is created");

    SdlTextureCatalog catalog(renderer);
    catalog.setRoot(PROVINCE_CHARACTER_STATUS_ICON_DIRECTORY);
    SDL_Texture* first = catalog.find("dress_swimsuit");
    require(first != nullptr, "PNG atlas icon is decoded and uploaded");
    require(catalog.find("dress_swimsuit") == first,
            "resolved icon texture is cached");
    require(catalog.find("dress_evening") != nullptr,
            "a second atlas tile resolves independently");

    catalog.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}

void testRequiresRoot()
{
    require(!SdlTextureCatalog::assetPath({}, "valid_icon"),
            "empty asset root is rejected");
}
}

int main()
{
    testBuildsSafeBmpPaths();\n    testResolvesAtlasTiles();
    testLoadsAndCachesAtlasTextures();
    testRejectsPathTraversalAndUnsupportedCharacters();
    testRequiresRoot();
    std::cout << "All SdlTextureCatalog tests passed\n";
    return 0;
}
