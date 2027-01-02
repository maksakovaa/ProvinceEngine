#include "Engine/Gameplay/World/LocationCatalog.h"

#include <cstdlib>
#include <iostream>
#include <string>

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
}

int main()
{
    LocationCatalog catalog;
    auto result = catalog.load(R"({
        "schemaVersion": 1,
        "locations": [
            {"id":"town_square","displayName":"Town square",
             "description":"The central square."},
            {"id":"home","displayName":"Home"}
        ]
    })");
    require(result.succeeded() && result.loadedCount == 2,
            "valid location catalog loads");
    const auto* square = catalog.find("town_square");
    require(square && square->displayName == "Town square",
            "location display name is available");
    require(square && square->description == "The central square.",
            "location description is available");
    const auto* home = catalog.find("home");
    require(home && home->description.empty(),
            "description is optional");
    require(catalog.find("missing") == nullptr,
            "unknown location returns null");

    result = catalog.load(R"({"schemaVersion":1,"locations":[
        {"id":"same","displayName":"One"},
        {"id":"same","displayName":"Two"}
    ]})");
    require(result.status == LocationCatalogLoadStatus::InvalidDocument,
            "duplicate IDs are rejected");
    require(catalog.size() == 2 && catalog.find("town_square"),
            "failed load leaves previous catalog intact");

    result = catalog.load("{");
    require(result.status == LocationCatalogLoadStatus::InvalidJson,
            "invalid JSON is reported");

    result = catalog.load(R"({"schemaVersion":2,"locations":[]})");
    require(result.status == LocationCatalogLoadStatus::InvalidDocument,
            "unsupported schema version is rejected");

    result = catalog.load(R"({"schemaVersion":1,"locations":[]})");
    require(result.succeeded() && catalog.size() == 0,
            "empty catalog is valid and replaces previous data");

    std::cout << "All location catalog tests passed\\n";
    return EXIT_SUCCESS;
}
