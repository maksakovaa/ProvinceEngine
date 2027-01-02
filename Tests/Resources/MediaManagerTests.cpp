#include "Engine/Resources/Media/MediaManager.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <unordered_map>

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

class FakeMediaBackend final : public IMediaBackend
{
public:
    MediaBackendHandle request(const MediaDefinition& definition) override
    {
        ++requestCalls;
        lastPath = definition.path;
        lastType = definition.type;
        const auto handle = nextHandle++;
        states.emplace(handle, MediaLoadState::Queued);
        return handle;
    }

    MediaLoadState state(MediaBackendHandle handle) const noexcept override
    {
        const auto it = states.find(handle);
        return it == states.end() ? MediaLoadState::Unknown : it->second;
    }

    void release(MediaBackendHandle handle) noexcept override
    {
        ++releaseCalls;
        states.erase(handle);
    }

    void setState(MediaBackendHandle handle, MediaLoadState value)
    {
        states[handle] = value;
    }

    MediaBackendHandle nextHandle = 1;
    int requestCalls = 0;
    int releaseCalls = 0;
    std::string lastPath;
    MediaType lastType = MediaType::Image;
    std::unordered_map<MediaBackendHandle, MediaLoadState> states;
};
}

int main()
{
    MediaCatalog catalog;
    const auto loaded = catalog.load(R"({
        "schemaVersion": 1,
        "media": [
            {"id":"home.image","type":"image","path":"Images/home.png"},
            {"id":"intro.video","type":"video","path":"Videos/intro.mp4"}
        ]
    })");
    require(loaded.succeeded(), "test media catalog loads");

    FakeMediaBackend backend;
    MediaManager manager(catalog, backend);

    const auto image = manager.request("home.image", MediaType::Image);
    require(image.valid(), "known resource returns a handle");
    require(backend.requestCalls == 1 && backend.lastPath == "Images/home.png",
            "backend receives the physical path from the catalog");
    require(manager.state(image) == MediaLoadState::Queued,
            "state is forwarded from backend");
    require(manager.backendHandle(image) == 1,
            "presentation can resolve the backend resource handle");

    const auto sameImage = manager.request("home.image", MediaType::Image);
    require(sameImage == image, "repeated request reuses the same handle");
    require(backend.requestCalls == 1 && manager.referenceCount(image) == 2,
            "repeated request increments references without reloading");

    backend.setState(1, MediaLoadState::Ready);
    require(manager.state(image) == MediaLoadState::Ready,
            "backend state changes are visible through manager");

    require(!manager.request("home.image", MediaType::Video).valid(),
            "wrong expected type is rejected");
    require(!manager.request("missing", MediaType::Image).valid(),
            "unknown media ID is rejected");
    require(backend.requestCalls == 1,
            "invalid requests do not reach backend");

    manager.release(image);
    require(manager.referenceCount(image) == 1 && backend.releaseCalls == 0,
            "release decrements reference count");
    manager.release(sameImage);
    require(manager.activeResourceCount() == 0 && backend.releaseCalls == 1,
            "last release unloads backend resource");

    require(manager.state(image) == MediaLoadState::Unknown,
            "released handles become unknown");
    require(manager.backendHandle(image) == 0,
            "released handles no longer resolve to backend resources");
    manager.release(image);
    require(backend.releaseCalls == 1,
            "releasing an unknown handle is harmless");

    const auto video = manager.request("intro.video", MediaType::Video);
    require(video.valid() && video != image,
            "new requests receive distinct handles");
    require(backend.lastPath == "Videos/intro.mp4"
                && backend.lastType == MediaType::Video,
            "video metadata is forwarded to backend");

    manager.release(video);

    const auto first = manager.request("home.image", MediaType::Image);
    const auto second = manager.request("intro.video", MediaType::Video);
    require(first && second && manager.activeResourceCount() == 2,
            "manager can own multiple resources before shutdown");
    manager.clear();
    require(manager.activeResourceCount() == 0
                && backend.releaseCalls == 4,
            "clear releases each backend resource regardless of reference count");
    manager.clear();
    require(backend.releaseCalls == 4,
            "clear is idempotent");
    require(manager.state(first) == MediaLoadState::Unknown
                && manager.backendHandle(second) == 0,
            "clear invalidates every outstanding handle");

    FakeMediaBackend destructorBackend;
    {
        MediaManager temporaryManager(catalog, destructorBackend);
        require(temporaryManager.request("home.image", MediaType::Image).valid(),
                "temporary manager acquires a resource");
    }
    require(destructorBackend.releaseCalls == 1
                && destructorBackend.states.empty(),
            "manager destructor releases resources not explicitly released");

    std::cout << "All media manager tests passed\n";
    return EXIT_SUCCESS;
}
