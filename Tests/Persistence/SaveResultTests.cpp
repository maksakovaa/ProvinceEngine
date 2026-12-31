#include "Engine/Persistence/SaveOperationResult.h"

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

SaveError makeError(
    SaveErrorCode code,
    std::string sectionId = {},
    std::string path = {},
    std::string message = {})
{
    return SaveError{
        code,
        std::move(sectionId),
        std::move(path),
        std::move(message)
    };
}

void testDefaultResultIsSuccess()
{
    const SaveOperationResult result;

    require(result.succeeded());
    require(result.errors().empty());
}

void testSingleErrorProducesFailure()
{
    SaveOperationResult result{
        makeError(
            SaveErrorCode::JsonParseFailed,
            {},
            "$",
            "Invalid JSON document")
    };

    require(!result.succeeded());
    require(result.errors().size() == 1);
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed);
    require(result.errors().front().path == "$");
}

void testMultipleErrorsArePreserved()
{
    SaveOperationResult result{
        makeError(SaveErrorCode::MissingRequiredSection, "characters"),
        makeError(SaveErrorCode::IntegrityValidationFailed, "world", "world.currentLocationId")
    };

    require(!result.succeeded());
    require(result.errors().size() == 2);
    require(result.errors()[0].sectionId == "characters");
    require(result.errors()[1].path == "world.currentLocationId");
}

void testErrorListCanBeMovedIntoResult()
{
    std::vector<SaveError> errors;
    errors.push_back(makeError(SaveErrorCode::FileReadFailed, {}, {}, "Cannot open file"));

    SaveOperationResult result{std::move(errors)};

    require(!result.succeeded());
    require(result.errors().size() == 1);
    require(result.errors().front().message == "Cannot open file");
}
}

int main()
{
    testDefaultResultIsSuccess();
    testSingleErrorProducesFailure();
    testMultipleErrorsArePreserved();
    testErrorListCanBeMovedIntoResult();
}
