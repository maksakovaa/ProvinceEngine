#pragma once

#include "../Layout/GameScreenLayout.h"
#include "CharacterStatus.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <optional>
#include <functional>
#include <string_view>
#include <string>
#include <vector>

// Presentation-only overlay for derived character statuses. It is intentionally
// separate from CharacterEffectsOverlay: statuses have no duration or stacks.
class CharacterStatusOverlay
{
public:
    static constexpr int iconSize = 32;
    static constexpr int iconGap = 8;
    static constexpr int inset = 12;

    static std::vector<CharacterStatus> buildItems(
        const CharacterStatusList& statuses)
    {
        return statuses.visibleInDisplayOrder();
    }

    static ScreenRect iconBounds(const ScreenRect& viewport, std::size_t index) noexcept
    {
        return {
            viewport.right() - inset - iconSize,
            viewport.y + inset + static_cast<int>(index) * (iconSize + iconGap),
            iconSize,
            iconSize
        };
    }

    static ScreenRect tooltipBounds(
        const ScreenRect& viewport,
        const ScreenRect& icon,
        std::size_t textLength) noexcept
    {
        const int width = std::min(
            std::max(0, viewport.width),
            std::min(280, std::max(120, static_cast<int>(textLength) * 8 + 16)));
        const int height = std::min(76, std::max(0, viewport.height));
        const int rightX = icon.right() + 8;
        const int leftX = icon.x - 8 - width;
        const int x = rightX + width <= viewport.right()
            ? rightX
            : (leftX >= viewport.x ? leftX : viewport.x);
        const int maxY = std::max(viewport.y, viewport.bottom() - height);
        return {x, std::clamp(icon.y, viewport.y, maxY), width, height};
    }

    static std::optional<std::size_t> hitTest(
        const ScreenRect& viewport,
        const std::vector<CharacterStatus>& items,
        int mouseX,
        int mouseY,
        bool visible) noexcept
    {
        if (!visible)
            return std::nullopt;

        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto bounds = iconBounds(viewport, i);
            if (bounds.right() > viewport.right()
                || bounds.bottom() > viewport.bottom())
                continue;
            if (mouseX >= bounds.x && mouseX < bounds.right()
                && mouseY >= bounds.y && mouseY < bounds.bottom())
                return i;
        }
        return std::nullopt;
    }

    static void render(
        SDL_Renderer* renderer,
        const ScreenRect& viewport,
        const std::vector<CharacterStatus>& items,
        bool visible,
        std::optional<std::size_t> hoveredIndex = std::nullopt,
        const std::function<SDL_Texture*(std::string_view)>& resolveTexture = {},
        const std::function<void(const ScreenRect&, std::string_view)>& drawTooltipText = {})
    {
        if (!renderer || !visible)
            return;

        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto bounds = iconBounds(viewport, i);
            if (bounds.bottom() > viewport.bottom() || bounds.right() > viewport.right())
                continue;

            const SDL_FRect rect{
                static_cast<float>(bounds.x), static_cast<float>(bounds.y),
                static_cast<float>(bounds.width), static_cast<float>(bounds.height)
            };
            SDL_Texture* texture = resolveTexture && !items[i].icon.empty()
                ? resolveTexture(items[i].icon)
                : nullptr;

            if (texture)
            {
                SDL_RenderTexture(renderer, texture, nullptr, &rect);
            }
            else
            {
                SDL_SetRenderDrawColor(
                    renderer,
                    hoveredIndex == i ? 105 : 70,
                    hoveredIndex == i ? 125 : 82,
                    hoveredIndex == i ? 155 : 96,
                    235);
                SDL_RenderFillRect(renderer, &rect);
                // Missing art is represented by a neutral geometric marker.
                // Do not expose internal resource IDs as UI text.
                SDL_SetRenderDrawColor(renderer, 205, 214, 226, 255);
                const SDL_FRect marker{
                    static_cast<float>(bounds.x + 9),
                    static_cast<float>(bounds.y + 9),
                    14.0f,
                    14.0f
                };
                SDL_RenderRect(renderer, &marker);
                SDL_RenderLine(
                    renderer,
                    static_cast<float>(bounds.x + 12),
                    static_cast<float>(bounds.y + 16),
                    static_cast<float>(bounds.x + 20),
                    static_cast<float>(bounds.y + 16));
                SDL_RenderLine(
                    renderer,
                    static_cast<float>(bounds.x + 16),
                    static_cast<float>(bounds.y + 12),
                    static_cast<float>(bounds.x + 16),
                    static_cast<float>(bounds.y + 20));
            }
        }

        if (hoveredIndex && *hoveredIndex < items.size())
        {
            const auto& item = items[*hoveredIndex];
            const auto icon = iconBounds(viewport, *hoveredIndex);
            const auto bounds = tooltipBounds(viewport, icon, item.tooltip.size());
            if (bounds.width <= 0 || bounds.height <= 0)
                return;

            const SDL_FRect tooltipRect{
                static_cast<float>(bounds.x), static_cast<float>(bounds.y),
                static_cast<float>(bounds.width), static_cast<float>(bounds.height)
            };
            SDL_SetRenderDrawColor(renderer, 20, 25, 34, 245);
            SDL_RenderFillRect(renderer, &tooltipRect);
            const ScreenRect textBounds{
                bounds.x + 8, bounds.y + 6,
                std::max(0, bounds.width - 16),
                std::max(0, bounds.height - 12)
            };
            if (drawTooltipText)
                drawTooltipText(textBounds, item.tooltip);
            else
            {
                SDL_SetRenderDrawColor(renderer, 245, 247, 250, 255);
                SDL_RenderDebugText(
                    renderer, tooltipRect.x + 8.0f, tooltipRect.y + 9.0f,
                    item.tooltip.c_str());
            }
        }
    }
};
