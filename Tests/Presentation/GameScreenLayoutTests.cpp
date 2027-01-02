#include "../../Engine/Presentation/Layout/GameScreenLayout.h"
#include "../../Engine/Presentation/Layout/VerticalScrollRange.h"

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

void testMediaFitsViewportWithoutDistortingAspectRatio()
{
    const ScreenRect viewport{10, 20, 800, 450};

    const auto landscape = fitMediaToViewport(viewport, 1920.0F, 1080.0F);
    require(landscape.width == 800.0F && landscape.height == 450.0F,
            "16:9 video fills a matching viewport");
    require(landscape.x == 10.0F && landscape.y == 20.0F,
            "matching media is aligned with viewport origin");

    const auto portrait = fitMediaToViewport(viewport, 720.0F, 1280.0F);
    require(portrait.height == 450.0F,
            "portrait media uses the available viewport height");
    require(portrait.width < 800.0F,
            "portrait media leaves horizontal letterboxing");
    require(portrait.x > viewport.x,
            "portrait media is horizontally centered");
    require(portrait.y == viewport.y,
            "portrait media touches the limiting vertical edges");
    require(portrait.width / portrait.height == 720.0F / 1280.0F,
            "portrait media aspect ratio is preserved");

    const auto ultrawide = fitMediaToViewport(viewport, 2560.0F, 1080.0F);
    require(ultrawide.width == 800.0F && ultrawide.height < 450.0F,
            "ultrawide media uses width and leaves vertical letterboxing");
    require(ultrawide.y > viewport.y,
            "ultrawide media is vertically centered");

    require(fitMediaToViewport(viewport, 0.0F, 1080.0F).width == 0.0F,
            "invalid media dimensions produce an empty destination");
    require(fitMediaToViewport({0, 0, 0, 100}, 1920.0F, 1080.0F).height == 0.0F,
            "empty viewport produces an empty destination");
}

void testVerticalScrollRangeClampsAndMovesWithinContent()
{
    require(VerticalScrollRange::maximumOffset(500, 200) == 300,
            "scroll range is content height minus viewport height");
    require(VerticalScrollRange::maximumOffset(100, 200) == 0,
            "content shorter than viewport cannot scroll");
    require(VerticalScrollRange::clampOffset(-20, 500, 200) == 0,
            "scroll offset cannot move before content start");
    require(VerticalScrollRange::clampOffset(900, 500, 200) == 300,
            "scroll offset cannot move beyond content end");
    require(VerticalScrollRange::scroll(100, 50, 500, 200) == 150,
            "scroll advances by the requested pixel delta");
    require(VerticalScrollRange::scroll(290, 50, 500, 200) == 300,
            "scroll clamps at the content end");
    require(VerticalScrollRange::scroll(10, -50, 500, 200) == 0,
            "scroll clamps at the content start");
    require(VerticalScrollRange::scroll(0, 100, 100, 200) == 0,
            "short content remains stationary");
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
    testMediaFitsViewportWithoutDistortingAspectRatio();
    testVerticalScrollRangeClampsAndMovesWithinContent();
    std::cout << "All GameScreenLayout tests passed\n";
    return 0;
}
