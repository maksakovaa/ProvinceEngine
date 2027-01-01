#include "Engine/Persistence/SaveDocumentMigrationRegistry.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testSequentialMigrationChain()
{
    SaveDocumentMigrationRegistry registry;
    require(registry.registerMigration(1, [](SaveValue& value, SaveError& error)
    {
        value["stepOne"] = true;
        error = {};
        return true;
    }).succeeded(), "register first migration");
    require(registry.registerMigration(2, [](SaveValue& value, SaveError& error)
    {
        value["stepTwo"] = true;
        error = {};
        return true;
    }).succeeded(), "register second migration");

    SaveValue source = {{"formatVersion", 1}, {"payload", "kept"}};
    SaveValue output = {{"sentinel", true}};
    const auto result = registry.migrate(source, 3, output);
    require(result.succeeded(), "complete migration chain succeeds");
    require(output["formatVersion"] == 3, "registry advances version after each step");
    require(output["stepOne"] && output["stepTwo"], "every migration step ran");
    require(output["payload"] == "kept", "unmodified data survives chain");
    require(source["formatVersion"] == 1 && !source.contains("stepOne"),
            "source document remains unchanged");
}

void testMissingMigrationStepPreservesOutput()
{
    SaveDocumentMigrationRegistry registry;
    require(registry.registerMigration(1, [](SaveValue&, SaveError& error)
    {
        error = {};
        return true;
    }).succeeded(), "register incomplete chain");
    SaveValue output = {{"sentinel", "unchanged"}};
    const auto result = registry.migrate(
        SaveValue{{"formatVersion", 1}}, 3, output);
    require(!result.succeeded(), "missing intermediate step rejected");
    require(result.errors().front().code == SaveErrorCode::UnsupportedFormatVersion,
            "missing step has explicit error");
    require(output["sentinel"] == "unchanged",
            "output remains unchanged after incomplete chain");
}

void testFailedMigrationIsAtomic()
{
    SaveDocumentMigrationRegistry registry;
    require(registry.registerMigration(1, [](SaveValue& value, SaveError& error)
    {
        value["partial"] = true;
        error = {SaveErrorCode::FormatMigrationFailed, {}, "payload", "deliberate failure"};
        return false;
    }).succeeded(), "register failing migration");
    SaveValue output = {{"sentinel", 42}};
    const auto result = registry.migrate(
        SaveValue{{"formatVersion", 1}}, 2, output);
    require(!result.succeeded(), "failed callback rejects migration");
    require(result.errors().front().path == "payload",
            "callback diagnostic is preserved");
    require(output["sentinel"] == 42 && !output.contains("partial"),
            "partial migration changes are discarded");
}

void testDuplicateAndInvalidRegistrationsRejected()
{
    SaveDocumentMigrationRegistry registry;
    require(!registry.registerMigration(1, {}).succeeded(),
            "empty callback rejected");
    require(!registry.registerMigration(
        std::numeric_limits<std::uint32_t>::max(),
        [](SaveValue&, SaveError&) { return true; }).succeeded(),
        "overflowing source version rejected");
    require(registry.registerMigration(1, [](SaveValue&, SaveError& error)
    {
        error = {};
        return true;
    }).succeeded(), "valid registration accepted");
    require(!registry.registerMigration(1, [](SaveValue&, SaveError& error)
    {
        error = {};
        return true;
    }).succeeded(), "duplicate source version rejected");
}

void testThrowingMigrationIsAtomic()
{
    SaveDocumentMigrationRegistry registry;
    require(registry.registerMigration(1, [](SaveValue& value, SaveError&)
    {
        value["partial"] = true;
        throw std::runtime_error("migration exploded");
        return true;
    }).succeeded(), "register throwing migration");

    SaveValue output = {{"sentinel", "preserved"}};
    const auto result = registry.migrate(
        SaveValue{{"formatVersion", 1}}, 2, output);
    require(!result.succeeded(), "throwing migration is rejected");
    require(result.errors().front().code == SaveErrorCode::FormatMigrationFailed,
            "throwing migration reports format migration failure");
    require(output.contains("sentinel") && !output.contains("partial"),
            "throwing migration leaves output unchanged");
}

void testSuccessfulCallbackWithErrorIsRejected()
{
    SaveDocumentMigrationRegistry registry;
    require(registry.registerMigration(1, [](SaveValue& value, SaveError& error)
    {
        value["partial"] = true;
        error = {SaveErrorCode::FormatMigrationFailed, {}, "payload", "inconsistent result"};
        return true;
    }).succeeded(), "register inconsistent migration");

    SaveValue output = {{"sentinel", 7}};
    const auto result = registry.migrate(
        SaveValue{{"formatVersion", 1}}, 2, output);
    require(!result.succeeded(), "success with diagnostic is rejected");
    require(result.errors().front().path == "payload",
            "callback diagnostic is retained");
    require(output.contains("sentinel") && !output.contains("partial"),
            "inconsistent callback result leaves output unchanged");
}

void testInvalidAndNewerVersionsRejected()
{
    SaveDocumentMigrationRegistry registry;
    SaveValue output = {{"sentinel", true}};
    auto result = registry.migrate(SaveValue{{"formatVersion", -1}}, 2, output);
    require(!result.succeeded()
                && result.errors().front().code == SaveErrorCode::InvalidSaveStructure,
            "negative version rejected");
    result = registry.migrate(SaveValue{{"formatVersion", 3}}, 2, output);
    require(!result.succeeded()
                && result.errors().front().code == SaveErrorCode::UnsupportedFormatVersion,
            "newer format rejected");
    require(output["sentinel"].get<bool>(), "invalid input leaves output unchanged");
}
}

int main()
{
    testSequentialMigrationChain();
    testMissingMigrationStepPreservesOutput();
    testFailedMigrationIsAtomic();
    testDuplicateAndInvalidRegistrationsRejected();
    testInvalidAndNewerVersionsRejected();
    testThrowingMigrationIsAtomic();
    testSuccessfulCallbackWithErrorIsRejected();
    std::cout << "All save document migration registry tests passed.\n";
    return 0;
}
