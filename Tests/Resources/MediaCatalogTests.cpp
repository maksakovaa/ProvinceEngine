#include "Engine/Resources/Media/IMediaLoader.h"
#include "Engine/Resources/Media/MediaCatalog.h"

#include <cstdlib>
#include <iostream>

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
    MediaCatalog catalog;
    auto result = catalog.load(R"({
        "schemaVersion": 1,
        "media": [
            {"id":"location.home.background","type":"image","path":"Images/Locations/home.png"},
            {"id":"event.intro.video","type":"video","path":"Videos/intro.mp4"},
            {"id":"service.rest.animation","type":"animation","path":"Animations/rest"}
        ]
    })");
    require(result.succeeded() && result.loadedCount == 3,
            "valid media catalog loads");

    const auto* image = catalog.find("location.home.background");
    require(image && image->type == MediaType::Image,
            "image metadata is available by logical ID");
    require(image && image->path == "Images/Locations/home.png",
            "physical path is kept inside the catalog");
    const auto* video = catalog.find("event.intro.video");
    require(video && video->type == MediaType::Video,
            "video type is decoded");
    const auto* animation = catalog.find("service.rest.animation");
    require(animation && animation->type == MediaType::Animation,
            "animation type is decoded");
    require(catalog.find("missing") == nullptr,
            "unknown media ID returns null");

    const MediaHandle invalid;
    const MediaHandle valid{42};
    require(!invalid.valid() && valid.valid() && valid.value() == 42,
            "media handles expose only opaque numeric identity");

    result = catalog.load(R"({"schemaVersion":1,"media":[
        {"id":"duplicate","type":"image","path":"a.png"},
        {"id":"duplicate","type":"image","path":"b.png"}
    ]})");
    require(result.status == MediaCatalogLoadStatus::InvalidDocument,
            "duplicate media IDs are rejected");
    require(catalog.size() == 3 && catalog.find("location.home.background"),
            "failed load preserves the previous catalog");

    result = catalog.load(R"({"schemaVersion":1,"media":[
        {"id":"bad","type":"texture","path":"bad.bin"}
    ]})");
    require(result.status == MediaCatalogLoadStatus::InvalidDocument,
            "unknown media types are rejected");

    result = catalog.load("{");
    require(result.status == MediaCatalogLoadStatus::InvalidJson,
            "invalid JSON is reported");

    result = catalog.load(R"({"schemaVersion":2,"media":[]})");
    require(result.status == MediaCatalogLoadStatus::InvalidDocument,
            "unsupported schema version is rejected");

    result = catalog.load(R"({"schemaVersion":1,"media":[]})");
    require(result.succeeded() && catalog.size() == 0,
            "empty catalog replaces previous contents");

    std::cout << "All media catalog tests passed\\n";
    return EXIT_SUCCESS;
}
