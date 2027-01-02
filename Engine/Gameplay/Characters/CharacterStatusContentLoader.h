#pragma once

#include "CharacterClothingStatusProvider.h"

#include <string>
#include <string_view>

struct CharacterStatusContentLoadResult
{
    bool succeeded = false;
    CharacterClothingStatusConfig config;
    std::string errorPath;
    std::string message;
};

class CharacterStatusContentLoader
{
public:
    CharacterStatusContentLoadResult load(
        std::string_view json,
        std::string_view locale = "en") const;
};
