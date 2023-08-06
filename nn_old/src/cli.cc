#include "cli.h"

#include <string>
#include <iostream>
#include <format>
#include <memory>
#include <fstream>

#include "dataset.h"
#include "network.h"
#include "util.h"

using namespace ChessNN;

namespace {

std::unique_ptr<std::ifstream> datasetFile = nullptr;
std::unique_ptr<ChessDataset> dataset = nullptr;

void loadNetwork(const std::string &path) {
    Network::load(path);

    std::cout << std::format("Successfully loaded network from {}", path) << std::endl;
}

void evaluateFen(const std::string &fen) {
    network->eval();

    auto tensor = fenToBoardTensor(fen).to(device);

    auto output = network->forward(tensor);
    auto value = output.template item<float>();

    std::cout << std::format("Evaluation: {:.2f}", value) << std::endl;
}

void loadDataset(const std::string &path) {
    datasetFile = std::make_unique<std::ifstream>(path, std::ios::in | std::ios::binary);
    if (!datasetFile->is_open()) {
        std::cout << std::format("Failed to open dataset file: {}", path) << std::endl;
        return;
    }

    dataset = std::make_unique<ChessDataset>(*datasetFile, 0.0, 1.0);

    std::cout << std::format("Loaded dataset with {} examples", dataset->size().value()) << std::endl;
}

void printExample(size_t index) {
    if (dataset == nullptr) {
        throw std::runtime_error("No dataset loaded");
    }

    if (index >= dataset->size()) {
        throw std::runtime_error("Index out of bounds");
    }

    auto example = dataset->get(index);
    auto &board = example.data;
    auto &target = example.target;

    std::string fen = boardTensorToFen(board);
    auto eval = target.template item<float>();

    std::cout << std::format("Example {}:", index) << std::endl;
    std::cout << std::format("    FEN: {}", fen) << std::endl;
    std::cout << std::format("    Eval: {:.2f}", eval) << std::endl;
}

void handleCommand(const std::string &command) {
    if (command == "help") {
        std::cout << "Commands:\n"
                  << "    help                      Show this help message\n"
                  << "    load_net <path>           Load a network\n"
                  << "    eval <fen>                Evaluate a position\n"
                  << "    load_dataset <path>       Load a dataset\n"
                  << "    print_example <index>     Print an example from the dataset\n"
                  << "    exit, quit                Exit the program" << std::endl;
        return;
    }

    if (command.starts_with("load_net ")) {
        loadNetwork(command.substr(9));
        return;
    }

    if (command.starts_with("eval ")) {
        evaluateFen(command.substr(5));
        return;
    }

    if (command.starts_with("load_dataset ")) {
        loadDataset(command.substr(13));
        return;
    }

    if (command.starts_with("print_example ")) {
        printExample(std::stoul(command.substr(14)));
        return;
    }

    if (command == "exit" || command == "quit") {
        std::exit(0);
    }

    std::cout << std::format("Unknown command: {}", command) << std::endl;
}

} // namespace

[[noreturn]] void ChessNN::cli() {
    std::cout << "ChessNN CLI\nType 'help' for a list of commands." << std::endl;

    while (true) { 
        std::string command;
        std::getline(std::cin, command);

        try {
            handleCommand(command);
        } catch (const std::exception &e) {
            std::cout << std::format("Uncaught exception: {}", e.what()) << std::endl;
        }
    }
}
