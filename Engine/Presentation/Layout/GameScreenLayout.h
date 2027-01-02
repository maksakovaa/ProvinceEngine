#pragma once

#include <algorithm>

struct ScreenRect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    int right() const noexcept { return x + width; }
    int bottom() const noexcept { return y + height; }
};

struct ScreenFRect
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
};

// Fits media into the viewport without cropping or distorting its aspect ratio.
inline ScreenFRect fitMediaToViewport(
    const ScreenRect& viewport,
    float mediaWidth,
    float mediaHeight) noexcept
{
    if (viewport.width <= 0 || viewport.height <= 0
        || mediaWidth <= 0.0F || mediaHeight <= 0.0F)
        return {};

    const float scale = std::min(
        static_cast<float>(viewport.width) / mediaWidth,
        static_cast<float>(viewport.height) / mediaHeight);
    const float width = mediaWidth * scale;
    const float height = mediaHeight * scale;
    return {
        static_cast<float>(viewport.x)
            + (static_cast<float>(viewport.width) - width) * 0.5F,
        static_cast<float>(viewport.y)
            + (static_cast<float>(viewport.height) - height) * 0.5F,
        width,
        height
    };
}

struct GameScreenLayoutMetrics
{
    int windowWidth = 0;
    int windowHeight = 0;

    int outerMargin = 10;
    int panelGap = 6;
    int sidebarWidth = 200;

    int gameHudHeight = 0;
    int statsHudHeight = 0;
    int buttonsPanelHeight = 0;
    int descriptionPanelHeight = 0;

    bool descriptionVisible = true;
};

struct GameScreenLayout
{
    ScreenRect viewport;
    ScreenRect descriptionPanel;

    ScreenRect gameHud;
    ScreenRect statsHud;
    ScreenRect buttonsPanel;
    ScreenRect actionsPanel;

    static GameScreenLayout calculate(const GameScreenLayoutMetrics& metrics) noexcept
    {
        GameScreenLayout result;

        const int width = std::max(0, metrics.windowWidth);
        const int height = std::max(0, metrics.windowHeight);
        const int margin = std::max(0, metrics.outerMargin);
        const int gap = std::max(0, metrics.panelGap);
        const int sidebarWidth = std::clamp(metrics.sidebarWidth, 0, width);

        const int sidebarX = std::max(margin, width - margin - sidebarWidth);
        const int leftX = std::min(margin, width);
        const int leftRight = std::max(leftX, sidebarX - gap);
        const int leftWidth = leftRight - leftX;

        const int contentTop = std::min(margin, height);
        const int contentBottom = height;
        const int availableLeftHeight = std::max(0, contentBottom - contentTop);

        int descriptionHeight = 0;
        if (metrics.descriptionVisible)
        {
            descriptionHeight = std::clamp(
                metrics.descriptionPanelHeight, 0, availableLeftHeight);
        }

        const int descriptionY = contentBottom - descriptionHeight;
        const int viewportBottom = metrics.descriptionVisible
            ? std::max(contentTop, descriptionY - gap)
            : contentBottom;

        result.viewport = {
            leftX,
            contentTop,
            leftWidth,
            std::max(0, viewportBottom - contentTop)
        };

        if (metrics.descriptionVisible)
        {
            result.descriptionPanel = {
                leftX,
                descriptionY,
                leftWidth,
                descriptionHeight
            };
        }

        const int sidebarXClamped = std::clamp(sidebarX, 0, width);
        const int actualSidebarWidth = std::max(0, width - margin - sidebarXClamped);
        const int panelWidth = actualSidebarWidth;
        const int panelX = sidebarXClamped;

        int y = contentTop;
        const auto takePanel = [&](int requestedHeight, int& currentY)
        {
            currentY = std::clamp(currentY, 0, height);
            const int panelHeight = std::clamp(
                requestedHeight, 0, height - currentY);
            const ScreenRect rect{panelX, currentY, panelWidth, panelHeight};
            currentY = std::min(height, currentY + panelHeight + gap);
            return rect;
        };

        result.gameHud = takePanel(metrics.gameHudHeight, y);
        result.statsHud = takePanel(metrics.statsHudHeight, y);
        result.buttonsPanel = takePanel(metrics.buttonsPanelHeight, y);

        const int actionsY = std::min(y, height);
        result.actionsPanel = {
            panelX,
            actionsY,
            panelWidth,
            std::max(0, height - actionsY)
        };

        return result;
    }
};
