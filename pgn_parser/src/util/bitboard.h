#pragma once

#include <cstdint>
#include <string>
#include <array>

#include "util.h"
#include "piece.h"

namespace PgnParser {

using Bitboard = uint64_t;

class Board;

namespace Bitboards {

std::string debug(Bitboard bitboard);

// Using PEXT bitboards for generating sliding piece attacks: https://www.chessprogramming.org/BMI2#PEXTBitboards
// (similar to magic bitboards, but without the magic :) )
struct PextTableEntry {
    Bitboard occupiedMask;  // The mask of occupied squares.
    Bitboard attackMask;    // Attacks on an empty board.
    uint32_t offset;        // The offset into the attack table.

    PextTableEntry() : occupiedMask(0), attackMask(0), offset(0) { }
    PextTableEntry(Bitboard occupiedMask, Bitboard attackMask, uint32_t offset) : occupiedMask(occupiedMask),
                                                                                  attackMask(attackMask),
                                                                                  offset(offset) { }
};

// Total 213.25 KiB
extern std::array<PextTableEntry, 64> diagonalPextTable;       // 1.5 KiB
extern std::array<PextTableEntry, 64> orthogonalPextTable;     // 1.5 KiB
extern std::array<uint16_t, 107648> slidingAttackTable;        // 210.25 KiB

extern std::array<Bitboard, 64> knightAttackTable;
extern std::array<Bitboard, 64> kingAttackTable;

// Table of bitboards with all the squares between two squares.
// See https://www.chessprogramming.org/Square_Attacked_By#0x88_Difference
extern std::array<Bitboard, 240> between0x88Table;



void init();



// No clue what this does but see https://www.chessprogramming.org/Square_Attacked_By#0x88_Difference
INLINE uint8_t x88Diff(Square from, Square to) {
    return to - from + (to | 7) - (from | 7) + 120;
}

// Returns a bitboard with all the squares between the two given squares, exclusive.
INLINE Bitboard between(Square a, Square b) {
    return Intrinsics::rol(between0x88Table[x88Diff(a, b)], a);
}



INLINE Bitboard knightAttacks(Square square) {
    return knightAttackTable[square];
}

INLINE Bitboard bishopAttacks(Square square, Bitboard occupied) {
    const PextTableEntry &entry = diagonalPextTable[square];

    uint16_t attackBits = slidingAttackTable[entry.offset + Intrinsics::pext(occupied, entry.occupiedMask)];
    return Intrinsics::pdep(attackBits, entry.attackMask);
}

INLINE Bitboard rookAttacks(Square square, Bitboard occupied) {
    const PextTableEntry &entry = orthogonalPextTable[square];

    uint16_t attackBits = slidingAttackTable[entry.offset + Intrinsics::pext(occupied, entry.occupiedMask)];
    return Intrinsics::pdep(attackBits, entry.attackMask);
}

INLINE Bitboard queenAttacks(Square square, Bitboard occupied) {
    return bishopAttacks(square, occupied) | rookAttacks(square, occupied);
}

INLINE Bitboard kingAttacks(Square square) {
    return kingAttackTable[square];
}



// Returns the bitboard of all pieces pinned to the king of the given color.
//
// This is an expensive function, so it should be called only when necessary.
Bitboard calculatePins(Color color, const Board &board, std::array<Bitboard, 64> &mobility);

} // namespace Bitboards

} // namespace PgnParser
