#include "Engine/Platform/SDL/SdlMediaBackend.h"

#include <cstdlib>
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
    require(!SdlMediaBackend::isSafeRelativePath("images\\\\..\\\\secret.png"),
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

void testRejectsUnsupportedAndInvalidResources()
{
    SDL_Surface* target = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    require(target != nullptr, "renderer target surface is created");
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    require(renderer != nullptr, "software renderer is created");

    SdlMediaBackend backend(renderer, PROVINCE_MEDIA_TEST_IMAGE_DIRECTORY);
    require(backend.request(
                {"video", MediaType::Video, "intro.mp4"}) == 0,
            "video is rejected by image-only backend");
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
    testRejectsUnsupportedAndInvalidResources();
    testRequiresRendererAndRoot();
    std::cout << "All SDL media backend tests passed\n";
    return EXIT_SUCCESS;
}
