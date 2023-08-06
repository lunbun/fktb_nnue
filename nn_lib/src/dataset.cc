#include "dataset.h"

#include <cstdint>
#include <fstream>
#include <iostream>

#include "util.h"

namespace NNLib {

namespace {

// @formatter:off
namespace ColorNamespace {
enum Color : uint8_t {
    White       = 0,
    Black       = 1
};
}
using Color = ColorNamespace::Color;

namespace PieceTypeNamespace {
enum PieceType : uint8_t {
    Pawn            = 0,
    Knight          = 1,
    Bishop          = 2,
    Rook            = 3,
    Queen           = 4,
    King            = 5
};
}
using PieceType = PieceTypeNamespace::PieceType;
// @formatter:on

} // namespace

ChessDataset::ChessDataset(std::ifstream file) : file_(std::move(file)) {
    // Get the size of the file.
    this->file_.seekg(0, std::ios::end);
    size_t fileSize = this->file_.tellg();
    this->file_.seekg(0, std::ios::beg);

    this->size_ = fileSize / BoardSize;
}

void ChessDataset::get(size_t index, float *boardData, float *evalData) {
    // Seek to the board position.
    this->file_.seekg(static_cast<std::streamoff>(index * BoardSize), std::ios::beg);

    // Read the board.
    uint8_t buffer[BoardSize];
    this->file_.read(reinterpret_cast<char *>(buffer), BoardSize);

    uint8_t *bufferIndex = buffer;

    uint64_t occupied = convertBigEndianToNativeEndian(*reinterpret_cast<uint64_t *>(bufferIndex));
    bufferIndex += sizeof(occupied);

    uint8_t byte;
    bool isFirstNibbleInByte = true;
    while (occupied) {
        uint8_t square = Intrinsics::bsf(occupied);
        occupied = Intrinsics::blsr(occupied);

        uint8_t nibble;
        if (isFirstNibbleInByte) {
            byte = *(bufferIndex++);
            nibble = byte >> 4;
            isFirstNibbleInByte = false;
        } else {
            nibble = byte & 0x0F;
            isFirstNibbleInByte = true;
        }

        auto pieceType = static_cast<PieceType>(nibble & 0x07);
        auto color = static_cast<Color>(nibble >> 3);

        uint32_t pieceIndex = static_cast<uint32_t>(color * 6 + pieceType) * 64 + square;
        boardData[pieceIndex] = 1.0f;
    }

    int32_t centipawns = convertBigEndianToNativeEndian(*reinterpret_cast<int32_t *>(bufferIndex));
    bufferIndex += sizeof(centipawns);

    evalData[0] = static_cast<float>(centipawns) / 100.0f;
}

} // namespace NNLib
