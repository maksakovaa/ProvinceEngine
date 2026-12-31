#include "SaveSystem.h"

#include <string>

SaveSystem::SaveSystem(
    SaveManager& manager,
    const SaveDocumentCodec& codec,
    const SaveFileStorage& storage) noexcept
    : m_manager(manager)
    , m_codec(codec)
    , m_storage(storage)
{
}

SaveOperationResult SaveSystem::save(
    const std::filesystem::path& path,
    const GameState& state)
{
    SaveValue document;
    auto result = m_manager.serialize(state, document);
    if (!result.succeeded())
        return result;

    std::string contents;
    result = m_codec.encode(document, contents);
    if (!result.succeeded())
        return result;

    return m_storage.write(path, contents);
}

SaveOperationResult SaveSystem::load(
    const std::filesystem::path& path,
    GameState& state)
{
    std::string contents;
    auto result = m_storage.read(path, contents);
    if (!result.succeeded())
        return result;

    SaveValue document;
    result = m_codec.decode(contents, document);
    if (!result.succeeded())
        return result;

    return m_manager.deserialize(document, state);
}
