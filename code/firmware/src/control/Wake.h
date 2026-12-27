#pragma once
#include <cstdint>

namespace Wake
{
    void begin();
    bool trained();
    bool check(const int16_t *pcm, int count, bool learn);
} // namespace Wake
