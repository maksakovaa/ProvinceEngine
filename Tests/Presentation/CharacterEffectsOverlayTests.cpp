#include "../../Engine/Presentation/Overlay/CharacterEffectsOverlay.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\\n';
        std::exit(1);
    }
}

void testMetadataAndFallback()
{
    CharacterEffectsOverlayConfig config;
    config.define("focused", {"", "FOC", "Focused", "Improved concentration"});
    const auto known = config.resolve({"focused", 30, 1});
    const auto unknown = config.resolve({"well_rested", std::nullopt, 2});
    require(known.icon == "FOC" && known.title == "Focused",
            "known effects use presentation metadata");
    require(unknown.title == "Well rested" && unknown.icon == "?",
            "unknown effects receive readable fallback metadata");
}

void testItemsPreserveGameplayOrderAndValues()
{
    CharacterEffectsOverlayConfig config;
    config.define("first", {"", "A", "First", "First effect"});
    config.define("second", {"", "B", "Second", "Second effect"});
    const std::vector<CharacterEffect> effects = {
        {"first", 45, 2}, {"second", std::nullopt, 1}
    };
    const auto items = CharacterEffectsOverlay::buildItems(effects, config);
    require(items.size() == 2 && items[0].presentation.id == "first"
                && items[1].presentation.id == "second",
            "overlay preserves active effect order");
    require(items[0].remainingGameMinutes == 45 && items[0].stacks == 2,
            "overlay view data contains duration and stacks");
    require(items[1].remainingGameMinutes == -1,
            "permanent effects are represented without a countdown");
}

void testViewportRelativeHitTestingAndVisibility()
{
    const ScreenRect viewport{100, 50, 500, 400};
    const std::vector<CharacterEffectOverlayItem> items = {
        {{"one", "1", "One", "Tip"}, 1, -1},
        {{"two", "2", "Two", "Tip"}, 1, -1}
    };
    const auto first = CharacterEffectsOverlay::iconBounds(viewport, 0);
    const auto second = CharacterEffectsOverlay::iconBounds(viewport, 1);
    require(first.x == 112 && first.y == 62,
            "first icon is positioned relative to viewport");
    require(second.y == 102,
            "icons are arranged vertically with a fixed gap");
    require(CharacterEffectsOverlay::hitTest(
                viewport, items, first.x + 1, first.y + 1, true) == 0,
            "visible icon can be hit-tested");
    require(!CharacterEffectsOverlay::hitTest(
                viewport, items, first.x + 1, first.y + 1, false),
            "hidden overlay never intercepts input");
    require(!CharacterEffectsOverlay::hitTest(
                viewport, items, first.x - 1, first.y + 1, true),
            "points outside icons do not hit");
}
}

int main()
{
    testMetadataAndFallback();
    testItemsPreserveGameplayOrderAndValues();
    testViewportRelativeHitTestingAndVisibility();
    std::cout << "All CharacterEffectsOverlay tests passed\\n";
    return 0;
}
