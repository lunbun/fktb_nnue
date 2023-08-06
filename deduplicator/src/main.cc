//
// Removes duplicate boards from the training data.
//
// Warning: This uses a LOT of memory. It essentially has to store the entire dataset in memory.
//

#include <iostream>
#include <cstdint>
#include <string>
#include <cstring>
#include <format>
#include <array>
#include <bit>
#include <fstream>
#include <cassert>
#include <unordered_set>

#define INLINE inline __forceinline

// Population count: returns the number of set bits in the integer.
INLINE uint8_t popcnt(uint64_t x) { return static_cast<uint8_t>(__popcnt64(x)); }

// Converts a value from big endian to native endian.
INLINE uint64_t convertBigEndianToNativeEndian(uint64_t value) {
    if constexpr (std::endian::native == std::endian::little) { // NOLINT
        return _byteswap_uint64(value);
    } else {
        return value;
    }
}



// Number of bytes per board in the binary format.
constexpr uint32_t BoardSize = 28;

// Number of bytes per board in the binary format, without the evaluation.
constexpr uint32_t BoardWithoutEvalSize = 24;

class Board {
public:
    INLINE explicit Board(const uint8_t *buffer);

    INLINE friend bool operator==(const Board &a, const Board &b) { return a.data_ == b.data_; }

    friend struct std::hash<Board>;

private:
    std::array<uint8_t, BoardWithoutEvalSize> data_;
};

template<>
struct std::hash<Board> {
    INLINE std::size_t operator()(const Board &board) const {
        return std::hash<std::string_view>()(std::string_view(reinterpret_cast<const char *>(board.data_.data()), board.data_.size()));
    }
};

INLINE Board::Board(const uint8_t *buffer) : data_() {
    uint64_t occupied = convertBigEndianToNativeEndian(*reinterpret_cast<const uint64_t *>(buffer));

    uint8_t pieceCount = popcnt(occupied);

    // Ceiling division of pieceCount / 2
    uint8_t piecesSize = (pieceCount + 1) / 2;

    uint32_t byteCount = 8 + piecesSize;
    assert(byteCount <= BoardWithoutEvalSize);

    std::memcpy(this->data_.data(), buffer, byteCount);
}

void deduplicate(size_t boardCount, std::istream &input, std::ostream &output) {
    std::unordered_set<Board> boards;

    for (size_t i = 0; i < boardCount; ++i) {
        if (i % 1000000 == 0) {
            std::cout << std::format("Processed {}/{} boards", i, boardCount) << std::endl;
        }

        uint8_t buffer[BoardSize];
        input.read(reinterpret_cast<char *>(buffer), BoardSize);

        Board board(buffer);

        if (boards.contains(board)) {
            continue;
        }

        // Add board to set
        boards.insert(board);

        // Write board to output file
        output.write(reinterpret_cast<const char *>(buffer), BoardSize);
    }
}



int main(int argc, char **argv) {
    // Get file path from command line arguments
    if (argc < 2) {
        std::cout << std::format("Usage: {} <training data file> <output file>", argv[0]) << std::endl;
        return 1;
    }

    std::string inputPath = argv[1];
    std::string outputPath = argv[2];

    std::ifstream inputFile(inputPath, std::ios::in | std::ios::binary);
    if (!inputFile) {
        std::cout << std::format("Failed to open input file: {}", inputPath) << std::endl;
        return 1;
    }

    // Read file size
    inputFile.seekg(0, std::ios::end);
    size_t size = inputFile.tellg();
    inputFile.seekg(0, std::ios::beg);

    size_t inputBoardCount = size / BoardSize;

    std::cout << std::format("Input file contains {} boards", inputBoardCount) << std::endl;

    // Open output file
    std::ofstream outputFile(outputPath, std::ios::out | std::ios::binary);
    if (!outputFile) {
        std::cout << std::format("Failed to open output file: {}", outputPath) << std::endl;
        return 1;
    }

    deduplicate(inputBoardCount, inputFile, outputFile);

    // Read size of output file
    outputFile.seekp(0, std::ios::end);
    size_t outputSize = outputFile.tellp();
    outputFile.seekp(0, std::ios::beg);

    size_t outputBoardCount = outputSize / BoardSize;
    std::cout << std::format("Output file contains {} boards", outputBoardCount) << std::endl;
}
