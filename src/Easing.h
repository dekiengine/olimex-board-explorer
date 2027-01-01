#pragma once

#include <cmath>

/// A step from `now` toward `goal`: fast at first, then slower, and there once
/// it is nearer than `close`.
inline float Toward(float now, float goal, float seconds, float speed, float close)
{
    const float next = goal + (now - goal) * std::exp(-seconds * speed);
    return std::fabs(next - goal) < close ? goal : next;
}
