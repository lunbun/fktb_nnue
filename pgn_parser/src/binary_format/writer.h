#pragma once

#include <fstream>

#include "util/board.h"

namespace PgnParser {

class BinaryWriter {
public:
    explicit BinaryWriter(const std::string &path);

    void writeBoard(const Board &board);

private:
    std::ofstream file_;
};

} // namespace PgnParser
