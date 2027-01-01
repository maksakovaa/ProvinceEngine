#pragma once

#include "SaveOperationResult.h"
#include "SaveValue.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>

class SaveDocumentMigrationRegistry final
{
public:
    using Migration = std::function<bool(SaveValue&, SaveError&)>;

    // Registers one deterministic step: fromVersion -> fromVersion + 1.
    SaveOperationResult registerMigration(
        std::uint32_t fromVersion,
        Migration migration);

    // Runs every required step on a temporary document. Output is unchanged
    // unless the complete chain succeeds.
    SaveOperationResult migrate(
        const SaveValue& document,
        std::uint32_t targetVersion,
        SaveValue& output) const;

    std::size_t size() const noexcept { return m_migrations.size(); }

private:
    std::map<std::uint32_t, Migration> m_migrations;
};
