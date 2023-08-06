#pragma once

#include <cstdint>

#include "util.h"

namespace PgnParser::Score {

constexpr int32_t Draw = 0;

INLINE int32_t mateIn(int32_t ply) {
    return INT32_MAX - ply;
}

INLINE int32_t matedIn(int32_t ply) {
    return -INT32_MAX + ply;
}

INLINE bool isMate(int32_t score) {
    return std::abs(score) >= (INT32_MAX - 255);
}

} // namespace PgnParser
