#pragma once

#include "INeedsTimeProcessor.h"
#include "INeedsRules.h"

// Executes needs rules in the same order as the source game's time update:
// all elapsed hourly steps first, then one consequences/normalization pass.
class NeedsTimeProcessor final : public INeedsTimeProcessor
{
public:
    explicit NeedsTimeProcessor(INeedsRules& rules) noexcept;

    void processHours(CharacterData& character, int hours) override;

private:
    INeedsRules& m_rules;
};
