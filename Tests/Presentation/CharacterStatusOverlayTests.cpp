#include "../../Engine/Presentation/Overlay/CharacterStatusOverlay.h"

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

void testItemsAreVisibleAndOrdered()
{
    CharacterStatusList statuses;
    statuses.add({"late", "L", "Late status", 20, true});
    statuses.add({"hidden", "H", "Hidden status", 10, false});
    statuses.add({"early", "E", "Early status", 5, true});

    const auto items = CharacterStatusOverlay::buildItems(statuses);
    require(items.size() == 2, "hidden statuses are not displayed");
    require(items[0].id == "early" && items[1].id == "late",
            "overlay follows configured display order");
}

void testViewportGeometryAndHitTesting()
{
    const ScreenRect viewport{100, 50, 500, 400};
    const std::vector<CharacterStatus> items = {
        {"one", "1", "First status", 1, true},
        {"two", "2", "Second status", 2, true}
    };
    const auto first = CharacterStatusOverlay::iconBounds(viewport, 0);
    const auto second = CharacterStatusOverlay::iconBounds(viewport, 1);
    require(first.x == 556 && first.y == 62,
            "first status icon is positioned relative to viewport");
    require(second.y == 102, "status icons use a vertical column");
    require(CharacterStatusOverlay::hitTest(
                viewport, items, first.x + 1, first.y + 1, true) == 0,
            "visible status icon can be hit-tested");
    require(!CharacterStatusOverlay::hitTest(
                viewport, items, first.x + 1, first.y + 1, false),
            "hidden overlay does not intercept input");
}

void testRenderResolvesEachVisibleIcon()
{
    SDL_Surface* target = SDL_CreateSurface(160, 120, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "overlay render target is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "overlay software renderer is created");

    SDL_Surface* iconSurface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    require(iconSurface != nullptr, "test icon surface is created");
    SDL_Texture* iconTexture = SDL_CreateTextureFromSurface(renderer, iconSurface);
    require(iconTexture != nullptr, "test icon texture is created");
    SDL_DestroySurface(iconSurface);

    const std::vector<CharacterStatus> items = {
        {"dress", "dress_casual", "Casual outfit", 1, true},
        {"unknown", "unmapped_status", "Unknown status", 2, true}
    };
    std::vector<std::string> requested;
    CharacterStatusOverlay::render(
        renderer,
        {0, 0, 160, 120},
        items,
        true,
        std::nullopt,
        [&](std::string_view id)
        {
            requested.emplace_back(id);
            return id == "dress_casual" ? iconTexture : nullptr;
        });

    require(requested.size() == 2,
            "renderer resolves each displayed icon through the texture catalog");
    require(requested[0] == "dress_casual" && requested[1] == "unmapped_status",
            "logical icon IDs are passed unchanged to the texture catalog");

    SDL_DestroyTexture(iconTexture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}

void testTooltipBoundsStayInsideViewport()
{
    const ScreenRect viewport{100, 50, 180, 90};
    const auto bounds = CharacterStatusOverlay::tooltipBounds(
        viewport, {112, 100, 32, 32}, 90);
    require(bounds.x >= viewport.x && bounds.right() <= viewport.right()
                && bounds.y >= viewport.y && bounds.bottom() <= viewport.bottom(),
            "tooltip remains inside viewport");
}
}

int main()
{
    testItemsAreVisibleAndOrdered();
    testViewportGeometryAndHitTesting();
    testRenderResolvesEachVisibleIcon();
    testTooltipBoundsStayInsideViewport();
    std::cout << "All CharacterStatusOverlay tests passed\n";
    return 0;
}
