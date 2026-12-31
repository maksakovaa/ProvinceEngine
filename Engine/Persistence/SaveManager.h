#pragma once

#include "ISaveSectionSerializer.h"
#include "SaveOperationResult.h"
#include "GameState/GameStateIntegrityValidator.h"

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Coordinates in-memory serialization of the complete GameState.
// File I/O and JSON text encoding belong to a separate persistence layer.
class SaveManager final
{
public:
    static constexpr std::uint32_t FormatVersion = 1;

    SaveOperationResult registerSerializer(
        std::unique_ptr<ISaveSectionSerializer> serializer);

    // Prevents further changes to the serializer registry.
    SaveOperationResult finalizeRegistration();

    bool registrationFinalized() const noexcept
    {
        return m_registrationFinalized;
    }

    // On failure, output remains unchanged.
    SaveOperationResult serialize(
        const GameState& state,
        SaveValue& output) const;

    // On failure, both state and preserved optional sections remain unchanged.
    SaveOperationResult deserialize(
        const SaveValue& document,
        GameState& state);

private:
    std::vector<std::unique_ptr<ISaveSectionSerializer>> m_serializers;
    std::unordered_map<std::string, ISaveSectionSerializer*> m_serializersById;

    // Unknown optional sections survive load -> save cycles.
    std::map<std::string, SaveValue> m_unknownOptionalSections;

    GameStateIntegrityValidator m_integrityValidator;
    bool m_registrationFinalized = false;
};
