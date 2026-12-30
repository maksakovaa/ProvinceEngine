#pragma once

// Inputs that affect Province's sleep calculation but are not yet part of
// the generic CharacterData model.
struct SleepRequest
{
    int alcoholLevel = 0;
    bool isSick = false;
    bool alarmEnabled = false;
    int alarmMinuteOfDay = 0;
};
