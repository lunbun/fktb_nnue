#pragma once

#include <cstdint>
#include <fstream>

namespace NNLib {

// Number of bytes per board in the binary format.
constexpr uint32_t BoardSize = 28;

class ChessDataset {
public:
    explicit ChessDataset(std::ifstream file);

    void get(size_t index, float *boardData, float *evalData);

    [[nodiscard]] size_t size() const { return this->size_; }

private:
    std::ifstream file_;
    uint64_t size_;
};

} // namespace NNLib
