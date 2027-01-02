#pragma once

#include "GameServiceRegistry.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

struct GameServiceText
{
    std::string id;
    std::string displayName;
    std::string description;
};

enum class GameServiceTextCatalogLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument
};

struct GameServiceTextCatalogLoadResult
{
    GameServiceTextCatalogLoadStatus status = GameServiceTextCatalogLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == GameServiceTextCatalogLoadStatus::Loaded;
    }
};

class GameServiceTextCatalog final
{
public:
    GameServiceTextCatalogLoadResult load(
        std::string_view document, const GameServiceRegistry& registry);

    const GameServiceText* find(std::string_view id) const;
    std::size_t size() const noexcept { return m_services.size(); }
    void clear() noexcept { m_services.clear(); }

private:
    std::unordered_map<std::string, GameServiceText> m_services;
};
