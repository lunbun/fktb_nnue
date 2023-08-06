#include <iostream>
#include <string>
#include <format>
#include <fstream>
#include <memory>

#include <torch/torch.h>

#include "cli.h"
#include "dataset.h"
#include "network.h"
#include "util.h"

using namespace ChessNN;

constexpr float LearningRate = 0.001f;
constexpr uint32_t BatchSize = 64;
constexpr uint32_t Epochs = 10;
constexpr uint32_t LogInterval = 15000;

std::unique_ptr<torch::optim::Optimizer> optimizer = nullptr;

template<typename DataLoader>
void trainLoop(DataLoader &dataLoader, size_t datasetSize) {
    network->train();

    size_t index = 0;
    size_t lastLogIndex = 0;
    double totalLossSinceLastLog = 0.0f;
    for (auto &batch : dataLoader) {
        // Log progress
        if (index % LogInterval == 0) {
            size_t batchesSinceLastLog = index - lastLogIndex;
            double averageLoss = totalLossSinceLastLog / static_cast<double>(batchesSinceLastLog);

            size_t datasetIndex = std::min(index * BatchSize, datasetSize);
            auto percentage = static_cast<float>(100.0 * static_cast<double>(datasetIndex) / static_cast<double>(datasetSize));

            std::cout
                << std::format("    [{}/{} ({:.0f}%)]        Average loss over {} batches: {:.4f}", datasetIndex, datasetSize,
                    percentage, batchesSinceLastLog, averageLoss) << std::endl;

            lastLogIndex = index;
            totalLossSinceLastLog = 0.0f;
        }

        // Move data to device
        auto data = batch.data.to(device);
        auto targets = batch.target.to(device).view({ -1, 1 });

        // Compute prediction and loss
        auto pred = network->forward(data);
        auto loss = torch::mse_loss(pred, targets);

        // Backpropagation
        optimizer->zero_grad();
        loss.backward();
        optimizer->step();

        index++;
        totalLossSinceLastLog += loss.template item<float>();
    }

    std::cout << "Done training\n" << std::endl;
}

template<typename DataLoader>
void testLoop(DataLoader &dataLoader, size_t datasetSize) {
    torch::NoGradGuard noGradGuard;
    network->eval();

    double totalLoss = 0.0f;
    for (const auto &batch : dataLoader) {
        auto data = batch.data.to(device);
        auto targets = batch.target.to(device).view({ -1, 1 });

        auto pred = network->forward(data);
        auto loss = torch::mse_loss(pred, targets);

        totalLoss += loss.template item<float>();
    }

    size_t datasetBatchCount = datasetSize / BatchSize;
    double averageLoss = totalLoss / static_cast<double>(datasetBatchCount);
    std::cout << std::format("Test set:\nAverage loss: {:.4f}", averageLoss) << std::endl;
}

void train() {
    constexpr const char *DatasetPath = "pgns/full_dedup.bin";

    std::ifstream file(DatasetPath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error(std::format("Failed to open file {}", DatasetPath));
    }

    std::cout << std::format("Loading dataset from {}", DatasetPath) << std::endl;

    auto trainSet = ChessDataset(file, 0.0, 0.9).map(torch::data::transforms::Stack<>());
    auto testSet = ChessDataset(file, 0.9, 1.0).map(torch::data::transforms::Stack<>());

    size_t trainSize = trainSet.size().value();
    size_t testSize = testSet.size().value();

    std::cout << std::format("Loaded {} training examples", trainSize) << std::endl;
    std::cout << std::format("Loaded {} test examples", testSize) << std::endl;

    auto trainLoader = torch::data::make_data_loader<torch::data::samplers::RandomSampler>(std::move(trainSet), BatchSize);
    auto testLoader = torch::data::make_data_loader<torch::data::samplers::RandomSampler>(std::move(testSet), BatchSize);

    optimizer = std::make_unique<torch::optim::Adam>(network->parameters(), torch::optim::AdamOptions(LearningRate));

    for (uint32_t i = 0; i < Epochs; ++i) {
        std::cout << std::format("Epoch {}\n-------------------------------", i + 1) << std::endl;
        trainLoop(*trainLoader, trainSize);
        testLoop(*testLoader, testSize);
    }

    // Save network
    torch::save(network, "nets/network.pt");
}

int main() {
    Network::init();

//    train();

    cli();
}
