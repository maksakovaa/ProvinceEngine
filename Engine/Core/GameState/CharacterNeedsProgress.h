#pragma once

// Persistent counters used by needs rules.
// These values are gameplay state, not derived presentation data.
struct CharacterNeedsProgress
{
    int hungryTime = 0;
    int noSleepTime = 0;
};
