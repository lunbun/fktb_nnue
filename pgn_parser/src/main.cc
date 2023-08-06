#include <string>
#include <format>
#include <atomic>
#include <chrono>
#include <thread>
#include <iostream>

#include "binary_format/writer.h"
#include "util/util.h"
#include "util/board.h"
#include "parser/parser.h"

using namespace PgnParser;



std::atomic<uint32_t> gamesPerSecond = 0;
std::atomic<uint32_t> totalGames = 0;

void printStats() {
    std::cout << std::format("{} games ({} games/second)", totalGames.load(std::memory_order_relaxed),
        gamesPerSecond.exchange(0, std::memory_order_relaxed)) << std::endl;
}

// IO loop that runs in a separate thread.
[[noreturn]] void ioLoop() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        printStats();
    }
}

void startIoLoop() {
    std::thread(ioLoop).detach();
}

INLINE void incrementGames() {
    gamesPerSecond.fetch_add(1, std::memory_order_relaxed);
    totalGames.fetch_add(1, std::memory_order_relaxed);
}



// Throws an InvalidPgnException if the PGN is invalid.
void readAndParsePgnFile(const std::string &path) {
    // Start the IO loop.
    startIoLoop();

    auto start = std::chrono::steady_clock::now();

    BufferedFileStringStream stream(path);
    BinaryWriter writer(path + ".bin");
    while (!stream.isEnd()) {
        Parser::readGame(stream, writer);

        incrementGames();
    }

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    std::cout << std::format("Parsed {} games in {} milliseconds.", totalGames.load(std::memory_order_relaxed), duration)
              << std::endl;
}



int main(int argc, char **argv) {
    if (argc != 2) {
        std::cout << std::format("Usage: {} <pgn file>", argv[0]) << std::endl;
        return 1;
    }

    Board::init();
    Bitboards::init();

    try {
        readAndParsePgnFile(argv[1]);
    } catch (const InvalidPgnException &e) {
        std::cout << e.what() << std::endl;
        return 1;
    }

    return 0;
}
