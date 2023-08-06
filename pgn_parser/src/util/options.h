#pragma once

#include <cstdint>

namespace PgnParser::Options {

// Exclude forced mate positions from the binary format?
constexpr bool IgnoreMatePositions =
#ifdef PGN_PARSER_IGNORE_MATE_POSITIONS
    true;
#else
    false;
#endif

// Exclude draw positions from the binary format?
//
// Note: This excludes ALL positions with a score of 0.0, not just positions with a draw score.
constexpr bool IgnoreDrawPositions =
#ifdef PGN_PARSER_IGNORE_DRAW_POSITIONS
    true;
#else
    false;
#endif

// Exclude positions where it is black to move from the binary format?
constexpr bool IgnoreBlackToMovePositions =
#ifdef PGN_PARSER_IGNORE_BLACK_TO_MOVE_POSITIONS
    true;
#else
    false;
#endif

// Flip the board (and colors) for black to move positions?
constexpr bool FlipBlackToMovePositions =
#ifdef PGN_PARSER_FLIP_BLACK_TO_MOVE_POSITIONS
    true;
#else
    false;
#endif

static_assert(IgnoreBlackToMovePositions ^ FlipBlackToMovePositions, "One of IgnoreBlackToMovePositions and FlipBlackToMovePositions must be enabled, but not both.");

} // namespace PgnParser::Options
