#include "bitboard.h"

#include <cstdint>
#include <string>
#include <array>

#include "util.h"
#include "piece.h"
#include "board.h"

namespace PgnParser {

std::string Bitboards::debug(PgnParser::Bitboard bitboard) {
    std::string result;
    for (int8_t rank = 7; rank >= 0; --rank) {
        for (int8_t file = 0; file < 8; ++file) {
            result += (bitboard & (1ULL << Square(file, rank))) ? '1' : '.';

            if (file != 7) {
                result += "  ";
            }
        }

        if (rank != 0) {
            result += '\n';
        }
    }
    return result;
}

// Total 213.25 KiB
std::array<Bitboards::PextTableEntry, 64> Bitboards::diagonalPextTable;         // 1.5 KiB
std::array<Bitboards::PextTableEntry, 64> Bitboards::orthogonalPextTable;       // 1.5 KiB
std::array<uint16_t, 107648> Bitboards::slidingAttackTable;                     // 210.25 KiB

std::array<Bitboard, 64> Bitboards::knightAttackTable;
std::array<Bitboard, 64> Bitboards::kingAttackTable;

std::array<Bitboard, 240> Bitboards::between0x88Table;

namespace {

// This is an expensive method, only call during initialization.
INLINE Bitboard generateBetween(Square a, Square b) {
    // Copied from https://www.chessprogramming.org/Square_Attacked_By#Pure_Calculation
    // @formatter:off
    constexpr uint64_t m1   = -1ULL;
    constexpr uint64_t a2a7 = 0x0001010101010100ULL;
    constexpr uint64_t b2g7 = 0x0040201008040200ULL;
    constexpr uint64_t h1b7 = 0x0002040810204080ULL; /* Thanks Dustin, g2b7 did not work for c1-a3 */
    uint64_t btwn, line, rank, file;

    btwn  = (m1 << a) ^ (m1 << b);
    file  =   (b & 7) - (a   & 7);
    rank  =  ((b | 7) -  a) >> 3 ;
    line  =      (   (file  &  7) - 1) & a2a7; /* a2a7 if same file */
    line += 2 * ((   (rank  &  7) - 1) >> 58); /* b1g1 if same rank */
    line += (((rank - file) & 15) - 1) & b2g7; /* b2g7 if same diagonal */
    line += (((rank + file) & 15) - 1) & h1b7; /* h1b7 if same antidiag */
    line *= btwn & -btwn; /* mul acts like shift by smaller square */
    return line & btwn;   /* return the bits on that line in-between */
    // @formatter:on
}

INLINE void initBetweenTable() {
    for (uint8_t a = 0; a < 64; ++a) {
        for (uint8_t b = 0; b < 64; ++b) {
            if (a == b) {
                continue;
            }

            uint8_t index = Bitboards::x88Diff(a, b);
            Bitboard between = generateBetween(a, b);
            Bitboards::between0x88Table[index] = Intrinsics::ror(between, a);
        }
    }
}



// This is an expensive method, only call during initialization.
Bitboard generateRayAttacks(Square square, int8_t fileDelta, int8_t rankDelta, Bitboard blockers) {
    Bitboard attacks = 0ULL;

    int32_t file = Square::file(square) + fileDelta;
    int32_t rank = Square::rank(square) + rankDelta;

    while (file >= 0 && file <= 7 && rank >= 0 && rank <= 7) {
        Square attack(file, rank);

        attacks |= (1ULL << attack);

        if (blockers & (1ULL << attack)) {
            break;
        }

        file += fileDelta;
        rank += rankDelta;
    }

    return attacks;
}

INLINE void initDiagonalAttacks(uint32_t &attackOffset) {
    for (uint8_t square = 0; square < 64; ++square) {
        // Generate the occupied mask for the square.
        Bitboard occupiedMask = 0ULL;
        {
            // Don't need to go all the way to the edge of the board since those squares will not affect the attacks
            // regardless of if they are occupied or not.
            int32_t file = Square::file(square) - 1;
            int32_t rank = Square::rank(square) - 1;
            while (file >= 1 && rank >= 1) {
                occupiedMask |= (1ULL << Square(file--, rank--));
            }

            file = Square::file(square) + 1;
            rank = Square::rank(square) - 1;
            while (file < 7 && rank >= 1) {
                occupiedMask |= (1ULL << Square(file++, rank--));
            }

            file = Square::file(square) - 1;
            rank = Square::rank(square) + 1;
            while (file >= 1 && rank < 7) {
                occupiedMask |= (1ULL << Square(file--, rank++));
            }

            file = Square::file(square) + 1;
            rank = Square::rank(square) + 1;
            while (file < 7 && rank < 7) {
                occupiedMask |= (1ULL << Square(file++, rank++));
            }
        }

        // Generate the attack mask for the square.
        Bitboard attackMask = 0ULL;
        attackMask |= generateRayAttacks(square, 1, 1, 0);
        attackMask |= generateRayAttacks(square, -1, 1, 0);
        attackMask |= generateRayAttacks(square, 1, -1, 0);
        attackMask |= generateRayAttacks(square, -1, -1, 0);

        // Generate all attacks for the square.
        assert(Intrinsics::popcnt(occupiedMask) <= 16 && "Too many occupied squares.");
        uint16_t attackCount = (1 << Intrinsics::popcnt(occupiedMask));

        for (uint16_t index = 0; index < attackCount; ++index) {
            Bitboard blockers = Intrinsics::pdep(index, occupiedMask);

            Bitboard attacks = 0ULL;

            attacks |= generateRayAttacks(square, 1, 1, blockers);
            attacks |= generateRayAttacks(square, -1, 1, blockers);
            attacks |= generateRayAttacks(square, 1, -1, blockers);
            attacks |= generateRayAttacks(square, -1, -1, blockers);

            uint64_t attackBits = Intrinsics::pext(attacks, attackMask);
            assert(attackBits <= UINT16_MAX && "Attack bits are too large.");
            Bitboards::slidingAttackTable[attackOffset + index] = static_cast<uint16_t>(attackBits);
        }

        Bitboards::diagonalPextTable[square] = { occupiedMask, attackMask, attackOffset };
        attackOffset += attackCount;
    }
}

INLINE void initOrthogonalAttacks(uint32_t &attackOffset) {
    for (uint8_t square = 0; square < 64; ++square) {
        // Generate the occupied mask for the square.
        Bitboard occupiedMask = 0ULL;
        {
            uint8_t file = Square::file(square);
            uint8_t rank = Square::rank(square);

            // Don't need to go all the way to the edge of the board since those squares will not affect the attacks
            // regardless of if they are occupied or not.
            for (uint8_t i = 1; i < file; ++i) {
                occupiedMask |= (1ULL << Square(i, rank));
            }
            for (uint8_t i = file + 1; i < 7; ++i) {
                occupiedMask |= (1ULL << Square(i, rank));
            }
            for (uint8_t i = 1; i < rank; ++i) {
                occupiedMask |= (1ULL << Square(file, i));
            }
            for (uint8_t i = rank + 1; i < 7; ++i) {
                occupiedMask |= (1ULL << Square(file, i));
            }
        }

        // Generate the attack mask for the square.
        Bitboard attackMask = 0ULL;
        attackMask |= generateRayAttacks(square, 1, 0, 0);
        attackMask |= generateRayAttacks(square, -1, 0, 0);
        attackMask |= generateRayAttacks(square, 0, 1, 0);
        attackMask |= generateRayAttacks(square, 0, -1, 0);

        // Generate all attacks for the square.
        assert(Intrinsics::popcnt(occupiedMask) <= 16 && "Too many occupied squares.");
        uint16_t attackCount = (1 << Intrinsics::popcnt(occupiedMask));

        for (uint16_t index = 0; index < attackCount; ++index) {
            Bitboard blockers = Intrinsics::pdep(index, occupiedMask);

            Bitboard attacks = 0ULL;

            attacks |= generateRayAttacks(square, 1, 0, blockers);
            attacks |= generateRayAttacks(square, -1, 0, blockers);
            attacks |= generateRayAttacks(square, 0, 1, blockers);
            attacks |= generateRayAttacks(square, 0, -1, blockers);

            uint64_t attackBits = Intrinsics::pext(attacks, attackMask);
            assert(attackBits <= UINT16_MAX && "Attack bits are too large.");
            Bitboards::slidingAttackTable[attackOffset + index] = static_cast<uint16_t>(attackBits);
        }

        Bitboards::orthogonalPextTable[square] = { occupiedMask, attackMask, attackOffset };
        attackOffset += attackCount;
    }
}

INLINE void initKnightAttacks() {
    Bitboards::knightAttackTable.fill(0);
    for (uint8_t index = 0; index < 64; ++index) {
        Bitboard attacks = 0ULL;

        uint8_t file = Square::file(index);
        uint8_t rank = Square::rank(index);

        if (file >= 2 && rank >= 1) attacks |= (1ULL << (index - 10));
        if (file >= 1 && rank >= 2) attacks |= (1ULL << (index - 17));
        if (file <= 6 && rank >= 2) attacks |= (1ULL << (index - 15));
        if (file <= 5 && rank >= 1) attacks |= (1ULL << (index - 6));
        if (file <= 5 && rank <= 6) attacks |= (1ULL << (index + 10));
        if (file <= 6 && rank <= 5) attacks |= (1ULL << (index + 17));
        if (file >= 1 && rank <= 5) attacks |= (1ULL << (index + 15));
        if (file >= 2 && rank <= 6) attacks |= (1ULL << (index + 6));

        Bitboards::knightAttackTable[index] = attacks;
    }
}

INLINE void initKingAttacks() {
    Bitboards::kingAttackTable.fill(0);
    for (uint8_t index = 0; index < 64; ++index) {
        Bitboard attacks = 0ULL;

        uint8_t file = Square::file(index);
        uint8_t rank = Square::rank(index);

        // @formatter:off
        if (file >= 1 && rank >= 1) attacks |= (1ULL << (index - 9));
        if (file >= 1)              attacks |= (1ULL << (index - 1));
        if (file >= 1 && rank <= 6) attacks |= (1ULL << (index + 7));
        if (rank >= 1)              attacks |= (1ULL << (index - 8));
        if (rank <= 6)              attacks |= (1ULL << (index + 8));
        if (file <= 6 && rank >= 1) attacks |= (1ULL << (index - 7));
        if (file <= 6)              attacks |= (1ULL << (index + 1));
        if (file <= 6 && rank <= 6) attacks |= (1ULL << (index + 9));
        // @formatter:on

        Bitboards::kingAttackTable[index] = attacks;
    }
}

} // namespace

void Bitboards::init() {
    initBetweenTable();

    uint32_t attackOffset = 0;
    initDiagonalAttacks(attackOffset);
    initOrthogonalAttacks(attackOffset);
    assert(attackOffset == slidingAttackTable.size() && "Sliding attack table size is incorrect.");

    initKnightAttacks();
    initKingAttacks();
}



// Slider attacks on an empty board.
INLINE Bitboard bishopAttacksOnEmpty(Square square) {
    return Bitboards::diagonalPextTable[square].attackMask;
}

INLINE Bitboard rookAttacksOnEmpty(Square square) {
    return Bitboards::orthogonalPextTable[square].attackMask;
}

INLINE Bitboard queenAttacksOnEmpty(Square square) {
    return bishopAttacksOnEmpty(square) | rookAttacksOnEmpty(square);
}

template<PieceType EnemySlider, Bitboard (*GenerateAttacksOnEmpty)(Square)>
INLINE Bitboard calculatePinsForSlider(Color color, const Board &board, std::array<Bitboard, 64> &mobility) {
    Bitboard pinned = 0ULL;

    Square king = board.king(color);
    Bitboard occupied = board.occupied();

    Bitboard enemySliders = board.bitboard({ ~color, EnemySlider });
    while (enemySliders) {
        Square slider = Intrinsics::bsf(enemySliders);
        enemySliders = Intrinsics::blsr(enemySliders);

        Bitboard between = Bitboards::between(king, slider);

        // Mask the between bitboard by the slider's attacks on an empty board, so that rooks cannot pin diagonally and bishops
        // cannot pin orthogonally.
        between &= GenerateAttacksOnEmpty(slider);

        // We have to mask all occupied pieces, not just friendly pieces because otherwise a slider could pin a friendly piece
        // through an enemy piece.
        //
        // If we calculate a pin on an enemy piece to our king, then it is actually a discovered check, not a pin. But it doesn't
        // matter since that entry in the pinned piece table won't ever be used, since we use the pinned piece table for
        // generating moves for friendly pieces.
        Bitboard piecesBetween = between & occupied;

        if (Intrinsics::popcnt(piecesBetween) == 1) {
            // The piece is pinned (the piece might be an enemy piece, in which case it's a discovered check).
            Square pinnedPiece = Intrinsics::bsf(piecesBetween);

            pinned |= (1ULL << pinnedPiece);

            // Allow the slider to be captured by the pinned piece.
            between |= (1ULL << slider);
            mobility[pinnedPiece] &= between;
        }
    }

    return pinned;
}

Bitboard Bitboards::calculatePins(Color color, const Board &board, std::array<Bitboard, 64> &mobility) {
    Bitboard pinned = 0ULL;

    pinned |= calculatePinsForSlider<PieceType::Bishop, bishopAttacksOnEmpty>(color, board, mobility);
    pinned |= calculatePinsForSlider<PieceType::Rook, rookAttacksOnEmpty>(color, board, mobility);
    pinned |= calculatePinsForSlider<PieceType::Queen, queenAttacksOnEmpty>(color, board, mobility);

    return pinned;
}

} // namespace PgnParser
