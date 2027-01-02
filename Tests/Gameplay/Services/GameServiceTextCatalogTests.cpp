#include "Engine/Gameplay/Services/GameServiceTextCatalog.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

class TestService final : public GameService
{
public:
    std::string_view id() const noexcept override { return "inventory"; }
    void execute(GameContext&) override {}
};
}

int main()
{
    GameServiceRegistry registry;
    require(registry.add(std::make_unique<TestService>()), "register test service");

    GameServiceTextCatalog catalog;
    const auto loaded = catalog.load(
        R"({"schemaVersion":1,"services":[{"id":"inventory","displayName":"Inventory","description":"Manage carried items."}]})",
        registry);
    require(loaded.succeeded(), "valid service text catalog loads");
    require(loaded.loadedCount == 1, "loaded count is reported");
    require(catalog.size() == 1, "catalog stores service text");

    const auto* entry = catalog.find("inventory");
    require(entry != nullptr, "service text can be found");
    require(entry->displayName == "Inventory", "display name is preserved");
    require(entry->description == "Manage carried items.", "description is preserved");
    require(catalog.find("missing") == nullptr, "unknown service text is absent");

    const auto unknown = catalog.load(
        R"({"schemaVersion":1,"services":[{"id":"missing","displayName":"Missing"}]})",
        registry);
    require(unknown.status == GameServiceTextCatalogLoadStatus::InvalidDocument,
            "unregistered service reference is rejected");
    require(catalog.size() == 1, "failed load preserves existing catalog");

    const auto duplicate = catalog.load(
        R"({"schemaVersion":1,"services":[{"id":"inventory","displayName":"One"},{"id":"inventory","displayName":"Two"}]})",
        registry);
    require(duplicate.status == GameServiceTextCatalogLoadStatus::InvalidDocument,
            "duplicate service text IDs are rejected");

    const auto malformed = catalog.load("{", registry);
    require(malformed.status == GameServiceTextCatalogLoadStatus::InvalidJson,
            "malformed JSON is reported");

    std::cout << "All GameServiceTextCatalog tests passed\n";
    return EXIT_SUCCESS;
}
