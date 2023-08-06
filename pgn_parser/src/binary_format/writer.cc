#include "writer.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>

#include "util/options.h"
#include "util/util.h"

namespace PgnParser {

BinaryWriter::BinaryWriter(const std::string &path) : file_() {
    this->file_ = std::ofstream(path, std::ios::out | std::ios::binary);
    if (!this->file_) {
        throw InvalidPgnException(std::format("Failed to open file: {}.", path));
    }
}

void BinaryWriter::writeBoard(const Board &board) {
    constexpr uint32_t BoardSize = 28;

    uint8_t buffer[BoardSize] = { 0 };
    uint8_t *bufferIndex = buffer;

    bool flipBoard = false;
    if constexpr (Options::FlipBlackToMovePositions) { // NOLINT
        flipBoard = (board.turn() == Color::Black);
    }

    // Write the occupied bitboard.
    Bitboard occupied = board.occupied();

    // Flip the occupied bitboard if the board is flipped.
    if (flipBoard) {
        occupied = Intrinsics::bswap(occupied);
    }

    Bitboard bigEndianOccupied = ensureBigEndian(occupied);

    std::memcpy(bufferIndex, &bigEndianOccupied, sizeof(Bitboard));
    bufferIndex += sizeof(Bitboard);


    // Write the piece nibbles.
    uint8_t byte = 0;
    bool isFirstNibbleInByte = true;
    while (occupied) {
        Square square = Intrinsics::bsf(occupied);
        occupied = Intrinsics::blsr(occupied);

        // If the board is flipped, flip the square back to the original orientation so that we can get the piece.
        if (flipBoard) {
            square = { square.file(), static_cast<uint8_t>(7 - square.rank()) };
        }

        Piece piece = board.pieceAt(square);
        assert(!piece.isEmpty());

        // Flip the piece colors if the board is flipped.
        if (flipBoard) {
            piece = { ~piece.color(), piece.type() };
        }

        // Write the piece nibble.
        uint8_t pieceType = piece.type();
        uint8_t nibble = (piece.color() << 3) | pieceType;
        if (isFirstNibbleInByte) {
            byte = nibble << 4;
            isFirstNibbleInByte = false;
        } else {
            byte |= nibble;
            *(bufferIndex++) = byte;
            isFirstNibbleInByte = true;
        }
    }

    // Write the last nibble if necessary.
    if (!isFirstNibbleInByte) {
        *(bufferIndex++) = byte;
    }

    // Write the evaluation score.
    int32_t eval = board.eval();

    // Negate the evaluation score if the board is flipped.
    if (flipBoard) {
        eval = -eval;
    }

    int32_t bigEndianEval = ensureBigEndian(eval);

    std::memcpy(bufferIndex, &bigEndianEval, sizeof(int32_t));
    bufferIndex += sizeof(int32_t);

    // Write the buffer to the file. The buffer is already padded with zeros, since we initialized it with { 0 }.
    this->file_.write(reinterpret_cast<char *>(buffer), BoardSize);
}

} // namespace PgnParser
