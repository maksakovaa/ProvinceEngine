#include "../../Engine/Presentation/Layout/GameScreenLayout.h"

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

void testDescriptionPanelReservesBottomLeftArea()
{
    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = 1280;
    metrics.windowHeight = 720;
    metrics.descriptionPanelHeight = 160;

    const auto layout = GameScreenLayout::calculate(metrics);

    require(layout.viewport.x == 10, "viewport starts at left margin");
    require(layout.viewport.y == 10, "viewport starts at top margin");
    require(layout.descriptionPanel.y == 560, "description panel is anchored to bottom");
    require(layout.descriptionPanel.height == 160, "description panel keeps configured height");
    require(layout.viewport.bottom() + metrics.panelGap == layout.descriptionPanel.y,
            "viewport and description panel are separated by panel gap");
    require(layout.viewport.right() < layout.gameHud.x,
            "viewport does not extend beneath right sidebar");
    require(layout.descriptionPanel.right() < layout.actionsPanel.x,
            "description panel does not extend beneath right sidebar");
}

void testHiddenDescriptionExpandsViewport()
{
    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = 1280;
    metrics.windowHeight = 720;
    metrics.descriptionVisible = false;

    const auto layout = GameScreenLayout::calculate(metrics);

    require(layout.descriptionPanel.width == 0 && layout.descriptionPanel.height == 0,
            "hidden description panel has empty geometry");
    require(layout.viewport.bottom() == metrics.windowHeight,
            "viewport expands to the bottom edge when description is hidden");
}

void testActionsPanelFillsRemainingSidebarToWindowBottom()
{
    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = 1280;
    metrics.windowHeight = 720;

    const auto layout = GameScreenLayout::calculate(metrics);

    require(layout.actionsPanel.bottom() == metrics.windowHeight,
            "actions panel reaches window bottom");
    require(layout.actionsPanel.x == layout.gameHud.x,
            "sidebar panels share the same horizontal position");
    require(layout.actionsPanel.width == layout.gameHud.width,
            "sidebar panels share the same width");
    require(layout.actionsPanel.y >= layout.buttonsPanel.bottom(),
            "actions panel follows buttons panel");
}

void testSmallWindowClampsAllRectangles()
{
    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = 180;
    metrics.windowHeight = 90;
    metrics.sidebarWidth = 200;
    metrics.descriptionPanelHeight = 500;

    const auto layout = GameScreenLayout::calculate(metrics);
    const ScreenRect* rects[] = {
        &layout.viewport, &layout.descriptionPanel,
        &layout.gameHud, &layout.statsHud, &layout.buttonsPanel,
        &layout.actionsPanel
    };

    for (const auto* rect : rects)
    {
        require(rect->width >= 0 && rect->height >= 0,
                "small window produces non-negative dimensions");
        require(rect->x >= 0 && rect->y >= 0,
                "small window produces non-negative origins");
        require(rect->right() <= metrics.windowWidth,
                "rectangle stays within horizontal bounds");
        require(rect->bottom() <= metrics.windowHeight,
                "rectangle stays within vertical bounds");
    }
}
}

int main()
{
    testDescriptionPanelReservesBottomLeftArea();
    testHiddenDescriptionExpandsViewport();
    testActionsPanelFillsRemainingSidebarToWindowBottom();
    testSmallWindowClampsAllRectangles();
    std::cout << "All GameScreenLayout tests passed\n";
    return 0;
}
