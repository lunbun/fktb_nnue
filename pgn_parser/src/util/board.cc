#include "board.h"

namespace PgnParser {

Board Board::startingPosition;

void Board::init() {
    // Initialize the starting position.
    Board &board = Board::startingPosition;

    board.bitboards_.fill(0ULL);
    board.kings_.fill(Square::Invalid);
    board.pieces_.fill(Piece::empty());

    for (uint8_t file = 0; file < 8; ++file) {
        board.addPiece(Piece::pawn(Color::White), Square(file, 1));
        board.addPiece(Piece::pawn(Color::Black), Square(file, 6));
    }

    board.addPiece(Piece::rook(Color::White), Square::A1);
    board.addPiece(Piece::knight(Color::White), Square::B1);
    board.addPiece(Piece::bishop(Color::White), Square::C1);
    board.addPiece(Piece::queen(Color::White), Square::D1);
    board.addKing(Color::White, Square::E1);
    board.addPiece(Piece::bishop(Color::White), Square::F1);
    board.addPiece(Piece::knight(Color::White), Square::G1);
    board.addPiece(Piece::rook(Color::White), Square::H1);

    board.addPiece(Piece::rook(Color::Black), Square::A8);
    board.addPiece(Piece::knight(Color::Black), Square::B8);
    board.addPiece(Piece::bishop(Color::Black), Square::C8);
    board.addPiece(Piece::queen(Color::Black), Square::D8);
    board.addKing(Color::Black, Square::E8);
    board.addPiece(Piece::bishop(Color::Black), Square::F8);
    board.addPiece(Piece::knight(Color::Black), Square::G8);
    board.addPiece(Piece::rook(Color::Black), Square::H8);

    board.turn() = Color::White;
    board.eval() = 0;
}

} // namespace PgnParser
