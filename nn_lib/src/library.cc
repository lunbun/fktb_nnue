#include <fstream>

#include "dataset.h"

using namespace NNLib;

extern "C" __declspec(dllexport) void *open_dataset(const char *path) {
    std::ifstream file(path, std::ios::in | std::ios::binary);
    if (!file) {
        return nullptr;
    }

    return new ChessDataset(std::move(file));
}

extern "C" __declspec(dllexport) void close_dataset(ChessDataset *dataset) {
    delete dataset;
}

extern "C" __declspec(dllexport) size_t get_dataset_size(ChessDataset *dataset) {
    return dataset->size();
}

extern "C" __declspec(dllexport) void get_dataset_item(ChessDataset *dataset, size_t index, float *boardData, float *evalData) {
    dataset->get(index, boardData, evalData);
}
