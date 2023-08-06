#include "dataset.h"

#include <array>
#include <cassert>
#include <cctype>

#include "network.h"
#include "util.h"

namespace ChessNN {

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

// WARNING: This is an expensive method, only use it for debugging.
std::string boardTensorToFen(const torch::Tensor &tensor) {
    std::string fen;

    // Iterate through the ranks in reverse order since FEN starts with the 8th rank.
    for (int8_t rank = 7; rank >= 0; --rank) {
        uint8_t emptyCount = 0;

        for (uint8_t file = 0; file < 8; ++file) {
            uint8_t square = rank * 8 + file;

            uint8_t color;
            uint8_t piece;

            for (color = Color::White; color <= Color::Black; ++color) {
                for (piece = PieceType::Pawn; piece <= PieceType::King; ++piece) {
                    uint32_t index = static_cast<uint32_t>(color * 6 + piece) * 64 + square;
                    auto item = tensor[index + InputFormat::PiecesOffset].item<float>();

                    if (item > 0.5f) {
                        goto hasPiece;
                    }
                }
            }

            // Empty square
            ++emptyCount;
            continue;

            // There is a piece on this square.
            hasPiece:
            if (emptyCount > 0) {
                fen += std::to_string(emptyCount);
                emptyCount = 0;
            }

            // @formatter:off
            char pieceChar;
            switch (piece) {
                case PieceType::Pawn:   pieceChar = 'p'; break;
                case PieceType::Knight: pieceChar = 'n'; break;
                case PieceType::Bishop: pieceChar = 'b'; break;
                case PieceType::Rook:   pieceChar = 'r'; break;
                case PieceType::Queen:  pieceChar = 'q'; break;
                case PieceType::King:   pieceChar = 'k'; break;
                default:                pieceChar = '?'; break;
            }
            // @formatter:on

            if (color == Color::White) {
                pieceChar = static_cast<char>(std::toupper(pieceChar));
            }

            fen += pieceChar;
        }

        if (emptyCount > 0) {
            fen += std::to_string(emptyCount);
        }

        if (rank > 0) {
            fen += '/';
        }
    }

    fen += " w - - 0 1";

    return fen;
}

// WARNING: This is an expensive method, only use it for debugging.
torch::Tensor fenToBoardTensor(const std::string &fen) {
    torch::Tensor tensor = torch::zeros({ InputFormat::Count }, torch::kFloat32);

    std::vector<std::string> components = split(fen, ' ');

    if (components.empty()) {
        throw std::runtime_error("Invalid FEN string. Missing pieces component.");
    }

    const std::string &pieces = components[0];
    uint8_t file = 0;
    uint8_t rank = 7;
    for (char c : pieces) {
        if (c == '/') {
            file = 0;
            --rank;
            continue;
        }

        if (std::isdigit(c)) {
            file += c - '0';
            continue;
        }

        // @formatter:off
        Color color = std::isupper(c) ? Color::White : Color::Black;
        PieceType pieceType;
        switch (std::tolower(c)) {
            case 'p':   pieceType = PieceType::Pawn; break;
            case 'n':   pieceType = PieceType::Knight; break;
            case 'b':   pieceType = PieceType::Bishop; break;
            case 'r':   pieceType = PieceType::Rook; break;
            case 'q':   pieceType = PieceType::Queen; break;
            case 'k':   pieceType = PieceType::King; break;
            default:    throw std::runtime_error(std::format("Invalid FEN string. Unknown piece type '{}'.", c));
        }
        // @formatter:on

        uint32_t index = static_cast<uint32_t>(color * 6 + pieceType) * 64 + rank * 8 + file;
        tensor[index + InputFormat::PiecesOffset] = 1.0f;

        ++file;
    }

    Color sideToMove = Color::White;
    if (components.size() > 1) {
        sideToMove = components[1] == "w" ? Color::White : Color::Black;
    }

    if (sideToMove != Color::White) {
        throw std::runtime_error("Only white to move is supported.");
    }

    return tensor;
}

ChessDataset::ChessDataset(std::ifstream &file, double startPercent, double endPercent) : file_(file) {
    // Get the size of the file.
    this->file_.seekg(0, std::ios::end);
    size_t fileSize = this->file_.tellg();
    this->file_.seekg(0, std::ios::beg);

    size_t boardCount = fileSize / BoardSize;

    // Get the offset and size of the dataset.
    this->offset_ = static_cast<size_t>(startPercent * static_cast<double>(boardCount));
    this->size_ = static_cast<size_t>((endPercent - startPercent) * static_cast<double>(boardCount));
}

ChessDataset::Example ChessDataset::get(size_t index) {
    assert(index < this->size_);

    // Seek to the board position.
    this->file_.seekg(static_cast<std::streamoff>((this->offset_ + index) * BoardSize), std::ios::beg);

    // Read the board.
    torch::Tensor boardTensor = torch::zeros({ InputFormat::PiecesCount }, torch::kFloat32);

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
        assert(pieceIndex < InputFormat::PiecesCount);

        boardTensor[pieceIndex + InputFormat::PiecesOffset] = 1.0f;
    }

    int32_t centipawns = convertBigEndianToNativeEndian(*reinterpret_cast<int32_t *>(bufferIndex));
    bufferIndex += sizeof(centipawns);

    float eval = static_cast<float>(centipawns) / 100.0f;

    // Create the example.
    torch::Tensor evalTensor = torch::tensor(eval, torch::kFloat32);

    return { boardTensor, evalTensor };
}

} // namespace ChessNN
