#pragma once

#include <nlohmann/json_fwd.hpp>

// SaveValue is the JSON value type used by persistence contracts.
// Include <nlohmann/json.hpp> in source files that construct or inspect values.
using SaveValue = nlohmann::json;
