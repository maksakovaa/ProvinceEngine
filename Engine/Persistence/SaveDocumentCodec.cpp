#include "SaveDocumentCodec.h"

#include <nlohmann/json.hpp>

#include <utility>

SaveOperationResult SaveDocumentCodec::encode(
    const SaveValue& document,
    std::string& output) const
{
    try
    {
        std::string encoded = document.dump(
            4, ' ', false, nlohmann::json::error_handler_t::strict);
        output.swap(encoded);
        return {};
    }
    catch (const nlohmann::json::exception& exception)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::JsonEncodeFailed,
                {},
                {},
                exception.what()
            }
        });
    }
}

SaveOperationResult SaveDocumentCodec::decode(
    std::string_view input,
    SaveValue& output) const
{
    try
    {
        SaveValue parsed = SaveValue::parse(input.begin(), input.end());
        output.swap(parsed);
        return {};
    }
    catch (const nlohmann::json::exception& exception)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::JsonParseFailed,
                {},
                {},
                exception.what()
            }
        });
    }
}
