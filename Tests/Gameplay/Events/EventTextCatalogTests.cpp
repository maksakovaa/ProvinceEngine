#include "Engine/Gameplay/Events/EventTextCatalog.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\\n';
        std::exit(EXIT_FAILURE);
    }
}

class TestEvent final : public Event
{
public:
    std::string_view id() const noexcept override { return "market_visit"; }
    void execute(GameContext&) override {}
};
}

int main()
{
    EventRegistry registry;
    require(registry.add(std::make_unique<TestEvent>()), "register test event");

    EventTextCatalog catalog;
    const auto loaded = catalog.load(
        R"({"schemaVersion":1,"events":[{"id":"market_visit","displayName":"Market visit","description":"Visit the town market."}]})",
        registry);
    require(loaded.succeeded(), "valid event text catalog loads");
    require(loaded.loadedCount == 1, "loaded count is reported");
    require(catalog.size() == 1, "catalog stores event text");

    const auto* text = catalog.find("market_visit");
    require(text != nullptr, "event text can be found");
    require(text->displayName == "Market visit", "display name is preserved");
    require(text->description == "Visit the town market.", "description is preserved");
    require(catalog.find("missing") == nullptr, "unknown event text is absent");

    const auto unknown = catalog.load(
        R"({"schemaVersion":1,"events":[{"id":"missing","displayName":"Missing"}]})",
        registry);
    require(unknown.status == EventTextCatalogLoadStatus::InvalidDocument,
            "unregistered event reference is rejected");
    require(catalog.size() == 1, "failed load does not replace existing catalog");

    const auto duplicate = catalog.load(
        R"({"schemaVersion":1,"events":[{"id":"market_visit","displayName":"One"},{"id":"market_visit","displayName":"Two"}]})",
        registry);
    require(duplicate.status == EventTextCatalogLoadStatus::InvalidDocument,
            "duplicate event text IDs are rejected");

    const auto malformed = catalog.load("{", registry);
    require(malformed.status == EventTextCatalogLoadStatus::InvalidJson,
            "malformed JSON is reported");

    std::cout << "All EventTextCatalog tests passed\\n";
    return EXIT_SUCCESS;
}
