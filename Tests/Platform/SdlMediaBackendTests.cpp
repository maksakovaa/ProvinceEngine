#include "Engine/Platform/SDL/SdlMediaBackend.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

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

void testPathValidation()
{
    require(SdlMediaBackend::isSafeRelativePath("images/scene.png"),
            "ordinary relative media path is accepted");
    require(!SdlMediaBackend::isSafeRelativePath("../secret.png"),
            "parent traversal is rejected");
    require(!SdlMediaBackend::isSafeRelativePath("images/../../secret.png"),
            "nested parent traversal is rejected");
    require(!SdlMediaBackend::isSafeRelativePath("/tmp/scene.png"),
            "absolute paths are rejected");
    require(!SdlMediaBackend::isSafeRelativePath("images\\..\\secret.png"),
            "Windows-style traversal is rejected on every platform");
    require(!SdlMediaBackend::isSafeRelativePath("C:/secret.png"),
            "Windows drive paths are rejected on every platform");
    require(!SdlMediaBackend::isSafeRelativePath(""),
            "empty paths are rejected");
}

void testLoadsAndReleasesImage()
{
    SDL_Surface* target = SDL_CreateSurface(128, 96, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "software renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "software renderer is created");

    SdlMediaBackend backend(
        renderer, PROVINCE_MEDIA_TEST_IMAGE_DIRECTORY);
    const MediaDefinition image{
        "test.atlas", MediaType::Image, "character_statuses.png"};

    const auto handle = backend.request(image);
    require(handle != 0, "valid PNG image loads");
    require(backend.state(handle) == MediaLoadState::Ready,
            "loaded image is ready");
    require(backend.texture(handle) != nullptr,
            "loaded image texture is accessible to presentation");
    require(backend.activeTextureCount() == 1,
            "loaded texture is tracked");

    backend.release(handle);
    require(backend.state(handle) == MediaLoadState::Unknown,
            "released texture becomes unknown");
    require(backend.texture(handle) == nullptr
                && backend.activeTextureCount() == 0,
            "release destroys and removes the texture");

    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}


void testLoadsAndPlaysAnimatedImage()
{
    // A compact two-frame GIF (100 ms red frame, 200 ms green frame).
    constexpr std::array<unsigned char, 111> gif{
        0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x02, 0x00, 0x02, 0x00, 0x81, 0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0xff, 0x0b, 0x4e, 0x45, 0x54, 0x53, 0x43, 0x41, 0x50, 0x45, 0x32, 0x2e, 0x30, 0x03, 0x01, 0x00, 0x00, 0x00, 0x21, 0xf9, 0x04, 0x08, 0x0a, 0x00, 0x00, 0x00, 0x2c, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x00, 0x08, 0x06, 0x00, 0x01, 0x08, 0x04, 0x10, 0x10, 0x00, 0x21, 0xf9, 0x04, 0x08, 0x14, 0x00, 0x00, 0x00, 0x2c, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x81, 0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x06, 0x00, 0x01, 0x08, 0x04, 0x10, 0x10, 0x00, 0x3b
    };

    const auto root = std::filesystem::temp_directory_path()
        / "province-engine-media-animation-test";
    std::filesystem::create_directories(root);
    const auto file = root / "two_frames.gif";
    {
        std::ofstream output(file, std::ios::binary);
        require(static_cast<bool>(output), "animation fixture file is created");
        output.write(reinterpret_cast<const char*>(gif.data()),
                     static_cast<std::streamsize>(gif.size()));
        require(static_cast<bool>(output), "animation fixture is written");
    }

    SDL_Surface* target = SDL_CreateSurface(32, 32, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "animation renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "animation software renderer is created");

    SdlMediaBackend backend(renderer, root);
    const auto handle = backend.request(
        {"test.animation", MediaType::Animation, "two_frames.gif"});
    require(handle != 0, "animated GIF loads");
    require(backend.state(handle) == MediaLoadState::Ready,
            "loaded animation is ready");
    require(backend.activeTextureCount() == 2,
            "each animation frame has a tracked texture");

    auto* firstFrame = backend.texture(handle, 0);
    auto* secondFrame = backend.texture(handle, 100);
    auto* loopedFrame = backend.texture(handle, 300);
    require(firstFrame != nullptr && secondFrame != nullptr,
            "animation frames are available");
    require(firstFrame != secondFrame,
            "animation advances according to frame delays");
    require(firstFrame == loopedFrame,
            "animation loops after the sum of its frame delays");

    backend.release(handle);
    require(backend.state(handle) == MediaLoadState::Unknown,
            "released animation becomes unknown");
    require(backend.activeTextureCount() == 0,
            "release destroys all animation frame textures");

    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
    std::filesystem::remove_all(root);
}

void testRejectsUnsupportedAndInvalidResources()
{
    SDL_Surface* target = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "software renderer is created");

    SdlMediaBackend backend(renderer, PROVINCE_MEDIA_TEST_IMAGE_DIRECTORY);
    require(backend.request(
                {"video", MediaType::Video, "intro.mp4"}) == 0,
            "video is rejected until a dedicated decoder is integrated");
    require(backend.request(
                {"unknown-animation", MediaType::Animation, "missing.gif"}) == 0,
            "missing animated image fails to load");
    require(!backend.lastError().empty(),
            "unsupported media reports a diagnostic");

    require(backend.request(
                {"missing", MediaType::Image, "missing.png"}) == 0,
            "missing image fails to load");
    require(!backend.lastError().empty(),
            "image loading failure reports a diagnostic");

    require(backend.request(
                {"traversal", MediaType::Image, "../secret.png"}) == 0,
            "path traversal never reaches the image loader");
    require(backend.activeTextureCount() == 0,
            "failed requests do not allocate tracked textures");

    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}

void testRequiresRendererAndRoot()
{
    SdlMediaBackend noRenderer;
    require(noRenderer.request(
                {"image", MediaType::Image, "image.png"}) == 0,
            "backend without renderer rejects requests");

    SDL_Surface* target = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "software renderer is created");

    SdlMediaBackend noRoot(renderer);
    require(noRoot.request(
                {"image", MediaType::Image, "image.png"}) == 0,
            "backend without asset root rejects requests");

    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}
}

int main()
{
    testPathValidation();
    testLoadsAndReleasesImage();
    testLoadsAndPlaysAnimatedImage();
    testRejectsUnsupportedAndInvalidResources();
    testRequiresRendererAndRoot();
    std::cout << "All SDL media backend tests passed\n";
    return EXIT_SUCCESS;
}
