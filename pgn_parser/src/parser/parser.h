#pragma once

#include <cstdint>

#include "binary_format/writer.h"
#include "util/util.h"
#include "util/board.h"

namespace PgnParser::Parser {

void readGame(StringStream &stream, BinaryWriter &writer);

} // namespace PgnParser::Parser
