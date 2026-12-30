#pragma once

class ITimeSystem
{
public:
    virtual ~ITimeSystem() = default;

    virtual int dayNumber() const noexcept = 0;
    virtual int minuteOfDay() const noexcept = 0;

    // Returns false if the requested change is invalid or would overflow.
    virtual bool advanceMinutes(int minutes) = 0;
};
