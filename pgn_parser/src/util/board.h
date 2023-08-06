#pragma once

#include <cstdint>
#include <string>
#include <array>
#include <format>

#include "util.h"
#include "bitboard.h"
#include "piece.h"

namespace PgnParser {

class Board {
public:
    static Board startingPosition;

    static void init();

    INLINE constexpr Board() : bitboards_(), kings_(), pieces_(), turn_(Color::White), eval_(0) { }

    [[nodiscard]] INLINE Bitboard bitboard(Piece piece) const;
    [[nodiscard]] INLINE Bitboard composite(Color color) const;
    [[nodiscard]] INLINE Bitboard occupied() const { return this->composite(Color::White) | this->composite(Color::Black); }

    [[nodiscard]] INLINE Square king(Color color) const { return this->kings_[color]; }
    [[nodiscard]] INLINE Piece pieceAt(Square square) const { return this->pieces_[square]; }

    [[nodiscard]] INLINE Color &turn() { return this->turn_; }
    [[nodiscard]] INLINE Color turn() const { return this->turn_; }

    [[nodiscard]] INLINE int32_t &eval() { return this->eval_; }
    [[nodiscard]] INLINE int32_t eval() const { return this->eval_; }

    INLINE void addKing(Color color, Square square);
    INLINE void moveKing(Color color, Square square);

    INLINE void addPiece(Piece piece, Square square);
    INLINE void removePiece(Piece piece, Square square);

    // Evaluation scores are not considered when comparing two boards.
    INLINE friend bool operator==(const Board &a, const Board &b);
    INLINE friend bool operator!=(const Board &a, const Board &b);

private:
    std::array<Bitboard, 10> bitboards_;
    std::array<Square, 2> kings_;
    std::array<Piece, 64> pieces_;
    Color turn_;
    int32_t eval_;

    INLINE void bitboard(Piece piece, Bitboard bitboard);
};

INLINE Bitboard Board::bitboard(Piece piece) const {
    assert(piece.type() != PieceType::King);
    assert(piece.type() != PieceType::Empty);
    return this->bitboards_[piece.color() * 5 + piece.type()];
}

INLINE void Board::bitboard(Piece piece, Bitboard bitboard) {
    assert(piece.type() != PieceType::King);
    assert(piece.type() != PieceType::Empty);
    this->bitboards_[piece.color() * 5 + piece.type()] = bitboard;
}

INLINE Bitboard Board::composite(Color color) const {
    Bitboard composite = 0ULL;

    // Pieces
    for (uint8_t i = 0; i < 5; ++i) {
        composite |= this->bitboards_[color * 5 + i];
    }

    // King
    composite |= (1ULL << this->king(color));

    return composite;
}

INLINE void Board::addKing(Color color, Square square) {
    this->pieces_[square] = Piece::king(color);
    this->kings_[color] = square;
}

INLINE void Board::moveKing(Color color, Square square) {
    assert(this->king(color) != Square::Invalid);
    assert(this->pieces_[square] == Piece::empty());

    this->pieces_[this->king(color)] = Piece::empty();
    this->pieces_[square] = Piece::king(color);
    this->kings_[color] = square;
}

INLINE void Board::addPiece(Piece piece, Square square) {
    assert(piece.type() != PieceType::King);
    assert(piece.type() != PieceType::Empty);
    assert(this->pieces_[square] == Piece::empty());

    this->bitboard(piece, this->bitboard(piece) ^ (1ULL << square));
    this->pieces_[square] = piece;
}

INLINE void Board::removePiece(Piece piece, Square square) {
    assert(piece.type() != PieceType::King);
    assert(piece.type() != PieceType::Empty);
    assert(this->pieces_[square] == piece);
    assert(this->bitboard(piece) & (1ULL << square));

    this->bitboard(piece, this->bitboard(piece) ^ (1ULL << square));
    this->pieces_[square] = Piece::empty();
}

// Evaluation scores are not considered when comparing two boards.
INLINE bool operator==(const Board &a, const Board &b) {
    return a.bitboards_ == b.bitboards_ && a.kings_ == b.kings_ && a.turn_ == b.turn_;
}

INLINE bool operator!=(const Board &a, const Board &b) {
    return a.bitboards_ != b.bitboards_ || a.kings_ != b.kings_ || a.turn_ != b.turn_;
}

} // namespace PgnParser
