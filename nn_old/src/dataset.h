#pragma once

#include <cstdint>
#include <string>

#include <torch/data.h>

namespace ChessNN {

// Number of bytes per board in the binary format.
constexpr uint32_t BoardSize = 28;

// WARNING: This is an expensive method, only use it for debugging.
std::string boardTensorToFen(const torch::Tensor &tensor);

// WARNING: This is an expensive method, only use it for debugging.
torch::Tensor fenToBoardTensor(const std::string &fen);

class ChessDataset : public torch::data::Dataset<ChessDataset> {
public:
    using Example = torch::data::Example<>;

    ChessDataset(std::ifstream &file, double startPercent, double endPercent);

    Example get(size_t index) override;

    [[nodiscard]] torch::optional<size_t> size() const override { return this->size_; }

private:
    std::ifstream &file_;

    // The offset and size of the dataset in the file. Offset and size are in the units of board positions (BoardSize bytes).
    size_t offset_;
    size_t size_;
};

} // namespace ChessNN
