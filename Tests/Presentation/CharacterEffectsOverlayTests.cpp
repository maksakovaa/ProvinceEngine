#include "../../Engine/Presentation/Overlay/CharacterEffectsOverlay.h"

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

void testTooltipBoundsStayInsideViewport()
{
    const ScreenRect viewport{100, 50, 180, 90};
    const ScreenRect rightIcon{112, 62, 32, 32};
    const auto rightTooltip = CharacterEffectsOverlay::tooltipBounds(
        viewport, rightIcon, 12);
    require(rightTooltip.x >= viewport.x
                && rightTooltip.right() <= viewport.right()
                && rightTooltip.y >= viewport.y
                && rightTooltip.bottom() <= viewport.bottom(),
            "tooltip remains inside viewport near its right edge");

    const ScreenRect lowerIcon{112, 100, 32, 32};
    const auto lowerTooltip = CharacterEffectsOverlay::tooltipBounds(
        viewport, lowerIcon, 80);
    require(lowerTooltip.x >= viewport.x
                && lowerTooltip.right() <= viewport.right()
                && lowerTooltip.y >= viewport.y
                && lowerTooltip.bottom() <= viewport.bottom(),
            "long tooltip remains inside viewport near its lower edge");

    const ScreenRect tinyViewport{4, 8, 20, 12};
    const auto tinyTooltip = CharacterEffectsOverlay::tooltipBounds(
        tinyViewport, {6, 9, 8, 8}, 100);
    require(tinyTooltip.width == 20 && tinyTooltip.height == 12,
            "tooltip is constrained to very small viewports");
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
    testTooltipBoundsStayInsideViewport();
    std::cout << "All CharacterEffectsOverlay tests passed\n";
    return 0;
}
