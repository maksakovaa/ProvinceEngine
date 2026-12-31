#include "Engine/Persistence/SaveDocumentCodec.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <iterator>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\\n';
        std::exit(1);
    }
}

void testEncodeDecodeRoundTrip()
{
    SaveDocumentCodec codec;
    const SaveValue source = {
        {"formatVersion", 1},
        {"sections", {
            {"world", {
                {"required", true},
                {"schemaVersion", 1},
                {"data", {{"currentLocationId", "дом"}}}
            }}
        }}
    };

    std::string encoded;
    const auto encodeResult = codec.encode(source, encoded);
    require(encodeResult.succeeded(), "encode succeeds");
    require(encoded.find('\\n') != std::string::npos,
            "encoded JSON is formatted across multiple lines");

    SaveValue decoded;
    const auto decodeResult = codec.decode(encoded, decoded);
    require(decodeResult.succeeded(), "decode succeeds");
    require(decoded == source, "decoded value equals source");
}

void testDecodeSupportsAnyJsonValue()
{
    SaveDocumentCodec codec;
    const std::string inputs[] = {
        "null", "true", "42", "\"text\"", "[1, 2, 3]"
    };
    const SaveValue expected[] = {
        nullptr, true, 42, "text", SaveValue::array({1, 2, 3})
    };

    for (std::size_t i = 0; i < std::size(inputs); ++i)
    {
        SaveValue decoded = "unchanged";
        const auto result = codec.decode(inputs[i], decoded);
        require(result.succeeded(), "valid JSON value decodes");
        require(decoded == expected[i], "decoded JSON value matches");
    }
}

void testMalformedJsonRejectedWithoutChangingOutput()
{
    SaveDocumentCodec codec;
    SaveValue output = {{"sentinel", true}};

    const auto result = codec.decode("{ invalid json", output);
    require(!result.succeeded(), "malformed JSON rejected");
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed,
            "parse error code reported");
    require(output == SaveValue{{"sentinel", true}},
            "decode output unchanged on failure");
}

void testTrailingDataRejectedWithoutChangingOutput()
{
    SaveDocumentCodec codec;
    SaveValue output = 123;

    const auto result = codec.decode("{\"valid\":true} trailing", output);
    require(!result.succeeded(), "trailing non-whitespace data rejected");
    require(output == 123, "output unchanged after trailing data");
}

void testEmptyInputRejected()
{
    SaveDocumentCodec codec;
    SaveValue output = false;

    const auto result = codec.decode({}, output);
    require(!result.succeeded(), "empty input rejected");
    require(output == false, "output unchanged after empty input");
}

void testEncodeFailureDoesNotChangeOutput()
{
    SaveDocumentCodec codec;
    SaveValue invalid = std::string(1, static_cast<char>(0xFF));
    std::string output = "keep-me";

    const auto result = codec.encode(invalid, output);
    require(!result.succeeded(), "invalid UTF-8 rejected during encoding");
    require(result.errors().front().code == SaveErrorCode::JsonEncodeFailed,
            "encode error code reported");
    require(output == "keep-me", "encode output unchanged on failure");
}
}

int main()
{
    testEncodeDecodeRoundTrip();
    testDecodeSupportsAnyJsonValue();
    testMalformedJsonRejectedWithoutChangingOutput();
    testTrailingDataRejectedWithoutChangingOutput();
    testEmptyInputRejected();
    testEncodeFailureDoesNotChangeOutput();

    std::cout << "All SaveDocumentCodec tests passed.\\n";
    return 0;
}
