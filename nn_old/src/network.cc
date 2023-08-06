#include "network.h"

#include <iostream>

#include <torch/torch.h>

namespace ChessNN {

ChessNetwork network = nullptr;
torch::DeviceType device = torch::kCPU;

ChessNetworkImpl::ChessNetworkImpl() {
    this->push_back(torch::nn::Linear(InputFormat::Count, 512));
    this->push_back(torch::nn::ReLU());
    this->push_back(torch::nn::Linear(512, 64));
    this->push_back(torch::nn::ReLU());
    this->push_back(torch::nn::Linear(64, 32));
    this->push_back(torch::nn::ReLU());
    this->push_back(torch::nn::Linear(32, 1));
}

void Network::init() {
    if (torch::cuda::is_available()) {
        device = torch::kCUDA;
    }

    std::cout << std::format("Using {} device", device == torch::kCUDA ? "cuda" : "cpu") << std::endl;

    network = ChessNetwork();
    network->to(device);
}

void Network::load(const std::string &path) {
    torch::load(network, path);
}

} // namespace ChessNN
