#pragma once

#include "INeedsRules.h"

// Core needs rules extracted from the original Province QSP.
// Pregnancy-specific recalculation is intentionally not implemented here:
// pregnancy is not yet represented in the engine's CharacterData model.
class ProvinceNeedsRules final : public INeedsRules
{
public:
    void applyBeforeHours(CharacterData& character) override;
    void applyHourly(CharacterData& character) override;
    void applyConsequences(CharacterData& character) override;
};
