#include "SaveSlotManager.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace
{
SaveOperationResult slotError(
    SaveErrorCode code,
    std::string path,
    std::string message)
{
    return SaveOperationResult({
        SaveError{code, {}, std::move(path), std::move(message)}
    });
}

bool isSlotCharacter(char ch) noexcept
{
    return (ch >= 'a' && ch <= 'z')
        || (ch >= 'A' && ch <= 'Z')
        || (ch >= '0' && ch <= '9')
        || ch == '_' || ch == '-';
}
}

SaveSlotManager::SaveSlotManager(
    SaveSystem& saveSystem,
    std::filesystem::path saveDirectory)
    : m_saveSystem(saveSystem)
    , m_saveDirectory(std::move(saveDirectory))
{
}

bool SaveSlotManager::isValidSlotId(std::string_view slotId) noexcept
{
    return !slotId.empty() && slotId.size() <= 64
        && std::all_of(slotId.begin(), slotId.end(), isSlotCharacter);
}

std::filesystem::path SaveSlotManager::pathFor(
    std::string_view slotId) const
{
    return m_saveDirectory / (std::string(slotId) + ".sav");
}

SaveOperationResult SaveSlotManager::save(
    std::string_view slotId,
    const GameState& state)
{
    if (!isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "Save slot ID must contain 1-64 ASCII letters, digits, '_' or '-'.");

    return m_saveSystem.save(pathFor(slotId), state);
}

SaveOperationResult SaveSlotManager::load(
    std::string_view slotId,
    GameState& state)
{
    if (!isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "Save slot ID must contain 1-64 ASCII letters, digits, '_' or '-'.");

    return m_saveSystem.load(pathFor(slotId), state);
}

bool SaveSlotManager::exists(std::string_view slotId) const
{
    if (!isValidSlotId(slotId))
        return false;

    std::error_code error;
    return std::filesystem::is_regular_file(pathFor(slotId), error)
        && !error;
}

SaveSlotListResult SaveSlotManager::list() const
{
    std::error_code error;
    if (!std::filesystem::exists(m_saveDirectory, error))
    {
        if (error)
        {
            return SaveSlotListResult(slotError(
                SaveErrorCode::FileReadFailed, m_saveDirectory.string(),
                "Save directory could not be inspected: " + error.message()));
        }
        return SaveSlotListResult(std::vector<SaveSlotInfo>{});
    }

    if (!std::filesystem::is_directory(m_saveDirectory, error) || error)
    {
        return SaveSlotListResult(slotError(
            SaveErrorCode::FileReadFailed, m_saveDirectory.string(),
            error ? "Save directory could not be inspected: " + error.message()
                  : "Save path is not a directory."));
    }

    std::vector<SaveSlotInfo> slots;
    std::filesystem::directory_iterator iterator(m_saveDirectory, error);
    const std::filesystem::directory_iterator end;

    while (!error && iterator != end)
    {
        const auto& entry = *iterator;
        std::error_code entryError;
        if (entry.is_regular_file(entryError) && !entryError
            && entry.path().extension() == ".sav")
        {
            const std::string id = entry.path().stem().string();
            if (isValidSlotId(id))
            {
                const auto size = entry.file_size(entryError);
                if (entryError)
                    break;

                const auto modified = entry.last_write_time(entryError);
                if (entryError)
                    break;

                slots.push_back({id, size, modified});
            }
        }

        iterator.increment(error);
    }

    if (error || iterator != end)
    {
        return SaveSlotListResult(slotError(
            SaveErrorCode.FileReadFailed, m_saveDirectory.string(),
            "Save directory could not be enumerated: "
                + (error ? error.message() : std::string("unknown error"))));
    }

    std::sort(slots.begin(), slots.end(),
        [](const SaveSlotInfo& left, const SaveSlotInfo& right)
        {
            return left.id < right.id;
        });

    return SaveSlotListResult(std::move(slots));
}

SaveOperationResult SaveSlotManager::remove(std::string_view slotId)
{
    if (!isValidSlotId(slotId))
        return slotError(SaveErrorCode.InvalidArgument, {},
                         "Save slot ID must contain 1-64 ASCII letters, digits, '_' or '-'.");

    const auto path = pathFor(slotId);
    std::error_code error;
    const bool removed = std::filesystem::remove(path, error);

    if (error)
        return slotError(SaveErrorCode::FileWriteFailed, path.string(),
                         "Save slot could not be removed: " + error.message());

    if (!removed)
        return slotError(SaveErrorCode.SaveSlotNotFound, path.string(),
                         "Save slot does not exist.");

    return {};
}
