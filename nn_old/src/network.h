#pragma once

#include <cstdint>
#include <string>
#include <memory>

#include <torch/nn.h>

namespace ChessNN {

// Input tensor format:
// @formatter:off
namespace InputFormat {
    // First 768 floats are the pieces.
    constexpr uint32_t PiecesOffset = 0;
    constexpr uint32_t PiecesCount = 768;
    constexpr uint32_t Count = PiecesCount;
}
// @formatter:on

class ChessNetworkImpl : public torch::nn::SequentialImpl {
public:
    ChessNetworkImpl();
};

TORCH_MODULE(ChessNetwork);

extern ChessNetwork network;
extern torch::DeviceType device;

namespace Network {

void init();
void load(const std::string &path);

} // namespace Network

} // namespace ChessNN
