#include "parser.h"

#include <cstdint>
#include <cassert>

#include "binary_format/writer.h"
#include "util/util.h"
#include "util/board.h"
#include "util/score.h"
#include "util/options.h"

namespace PgnParser {

namespace {

// Throws an InvalidPgnException if the PGN is invalid.
INLINE void skipTag(StringStream &stream) {
    // Skip the opening bracket.
    stream.skipUnsafe();

    // Skip the tag.
    while (stream.next() != ']') { }

    stream.skipWhitespace();
}

// Throws an InvalidPgnException if the PGN is invalid.
INLINE void skipAllTags(StringStream &stream) {
    while (!stream.isEnd() && stream.peek() == '[') {
        skipTag(stream);
    }
}



// Returns true if the character is a valid file character.
INLINE constexpr bool isFileChar(char c) {
    return c >= 'a' && c <= 'h';
}

// Returns true if the character is a valid rank character.
INLINE constexpr bool isRankChar(char c) {
    return c >= '1' && c <= '8';
}

// Returns true if the file/rank is in bounds.
INLINE constexpr bool isFileOrRankInBounds(int32_t line) {
    return line >= 0 && line < 8;
}

// Returns the direction in which a pawn moves.
INLINE constexpr int8_t forward(Color color) {
    return color == Color::White ? 1 : -1;
}

// Reads a pawn capture move in SAN (Standard Algebraic Notation), and returns the from and to squares. Also removes the captured
// piece from the board.
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readPawnCaptureSanMove(StringStream &stream, Square &from, Square &to, uint8_t fromFile, Color turn, Board &board) {
    // Skip the 'x'.
    stream.skipUnsafe();

    if (!isFileChar(stream.peek())) {
        throw InvalidPgnException(std::format("Expected file character in pawn capture, got '{}' instead.", stream.peek()));
    }
    uint8_t toFile = stream.next() - 'a';

    if (!isRankChar(stream.peek())) {
        throw InvalidPgnException(std::format("Expected rank character in pawn capture, got '{}' instead.", stream.peek()));
    }
    uint8_t toRank = stream.next() - '1';

    int32_t fromRank = toRank - forward(turn);
    if (!isFileOrRankInBounds(fromRank)) {
        throw InvalidPgnException(std::format("Out of bounds rank in pawn capture: {}.", fromRank + 1));
    }

    from = Square(fromFile, fromRank);
    to = Square(toFile, toRank);

    Square captureSquare = to;
    Bitboard enemyPieces = board.composite(~turn);

    if (!(enemyPieces & (1ULL << to))) {
        // There was no piece on the to square, it might have been an en passant capture.
        Square enPassantSquare(toFile, fromRank);

        Bitboard enemyPawns = board.bitboard(Piece::pawn(~turn));
        if (enemyPawns & (1ULL << enPassantSquare)) {
            captureSquare = enPassantSquare;
        }
    }

    // Remove the captured piece from the board.
    board.removePiece(board.pieceAt(captureSquare), captureSquare);
}

// Reads a pawn quiet move in SAN (Standard Algebraic Notation), and returns the from and to squares.
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readPawnQuietSanMove(StringStream &stream, Square &from, Square &to, uint8_t fromFile, Color turn, Board &board) {
    if (!isRankChar(stream.peek())) {
        throw InvalidPgnException(std::format("Expected rank character in pawn move, got '{}' instead.", stream.peek()));
    }
    uint8_t toRank = stream.next() - '1';

    to = Square(fromFile, toRank);

    // Single push
    int32_t fromRank = toRank - forward(turn);
    if (!isFileOrRankInBounds(fromRank)) {
        throw InvalidPgnException(std::format("Out of bounds rank in pawn move: {}.", toRank + 1));
    }

    from = Square(fromFile, fromRank);

    // If the pawn is not on the expected rank, check if it is a double push.
    Bitboard bitboard = board.bitboard(Piece::pawn(turn));
    if (!(bitboard & (1ULL << from))) {
        // Double push
        uint8_t doublePushRank = (turn == Color::White ? 2 : 5);
        if (fromRank == doublePushRank) {
            fromRank -= forward(turn);
            from = Square(fromFile, fromRank);
        }
    }
}

// Makes a pawn move in SAN (Standard Algebraic Notation).
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void makePawnSanMove(StringStream &stream, uint8_t fromFile, Color turn, Board &board) {
    Square from, to;

    if (stream.peek() == 'x') { // Capture
        readPawnCaptureSanMove(stream, from, to, fromFile, turn, board);
    } else { // Quiet
        readPawnQuietSanMove(stream, from, to, fromFile, turn, board);
    }

    Bitboard bitboard = board.bitboard(Piece::pawn(turn));

    // Check if the pawn is on the expected square.
    if (!(bitboard & (1ULL << from))) {
        throw InvalidPgnException(std::format("Invalid pawn move from {}{} to {}{}.", static_cast<char>('a' + from.file()),
            static_cast<char>('1' + from.rank()), static_cast<char>('a' + to.file()), static_cast<char>('1' + to.rank())));
    }

    // Remove the pawn from its old square.
    board.removePiece(Piece::pawn(turn), from);

    if (stream.peek() == '=') { // Promotion

        stream.skipUnsafe();

        // @formatter:off
        char promotionPiece = stream.next();
        PieceType promotionType;
        switch (promotionPiece) {
            case 'Q': promotionType = PieceType::Queen;     break;
            case 'R': promotionType = PieceType::Rook;      break;
            case 'B': promotionType = PieceType::Bishop;    break;
            case 'N': promotionType = PieceType::Knight;    break;
            default: throw InvalidPgnException(std::format("Invalid promotion piece: '{}'.", promotionPiece));
        }
        // @formatter:on

        // Add the promoted piece to its new square.
        board.addPiece({ turn, promotionType }, to);

    } else { // Quiet

        // Add the pawn to its new square.
        board.addPiece(Piece::pawn(turn), to);

    }
}

// Makes a king-side castling move.
INLINE void makeKingSideCastleMove(Color turn, Board &board) {
    uint8_t rank = (turn == Color::White ? 0 : 7);

    if (board.king(turn) != Square(4, rank)) {
        throw InvalidPgnException("Invalid king-side castle: king is not on e1/e8.");
    }

    board.moveKing(turn, { 6, rank });
    board.removePiece(Piece::rook(turn), { 7, rank });
    board.addPiece(Piece::rook(turn), { 5, rank });
}

// Makes a queen-side castling move.
INLINE void makeQueenSideCastleMove(Color turn, Board &board) {
    uint8_t rank = (turn == Color::White ? 0 : 7);

    if (board.king(turn) != Square(4, rank)) {
        throw InvalidPgnException("Invalid queen-side castle: king is not on e1/e8.");
    }

    board.moveKing(turn, { 2, rank });
    board.removePiece(Piece::rook(turn), { 0, rank });
    board.addPiece(Piece::rook(turn), { 3, rank });
}

// Makes a castling move in SAN (Standard Algebraic Notation).
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void makeCastleSanMove(StringStream &stream, Color turn, Board &board) {
    // Number of O's in the castling move. There is already one O that was read since we are in this function.
    uint8_t countO = 1;
    while (!stream.isEnd() && stream.peek() == '-') {
        countO++;

        stream.skipUnsafe();

        if (stream.isEnd() || stream.peek() != 'O') {
            throw InvalidPgnException(std::format("Expected 'O' in castling move, got '{}' instead.", stream.peek()));
        }

        stream.skipUnsafe();
    }

    if (countO == 2) {
        makeKingSideCastleMove(turn, board);
    } else if (countO == 3) {
        makeQueenSideCastleMove(turn, board);
    } else {
        throw InvalidPgnException(std::format("Invalid castling move with {} O's.", countO));
    }
}

// Makes a non-pawn move in SAN (Standard Algebraic Notation).
//
// Throws an InvalidPgnException if the PGN is invalid.
template<PieceType Type>
INLINE void makePieceSanMove(StringStream &stream, Color turn, Board &board);

// Makes a king move in SAN (Standard Algebraic Notation).
//
// Throws an InvalidPgnException if the PGN is invalid.
template<>
INLINE void makePieceSanMove<PieceType::King>(StringStream &stream, Color turn, Board &board) {
    // Captures are denoted by an 'x' character.
    bool isCapture = (stream.peek() == 'x');
    if (isCapture) {
        stream.skipUnsafe();
    }

    if (!isFileChar(stream.peek())) {
        throw InvalidPgnException(std::format("Expected file character in king move, got '{}' instead.", stream.peek()));
    }
    uint8_t toFile = stream.next() - 'a';

    if (!isRankChar(stream.peek())) {
        throw InvalidPgnException(std::format("Expected rank character in king move, got '{}' instead.", stream.peek()));
    }
    uint8_t toRank = stream.next() - '1';

    Square to(toFile, toRank);

    // Remove the captured piece.
    if (isCapture) {
        board.removePiece(board.pieceAt(to), to);
    }

    board.moveKing(turn, to);
}

// Makes a knight/bishop/rook/queen move in SAN (Standard Algebraic Notation).
//
// Throws an InvalidPgnException if the PGN is invalid.
template<PieceType Type>
INLINE void makePieceSanMove(StringStream &stream, Color turn, Board &board) {
    static_assert(Type == PieceType::Knight || Type == PieceType::Bishop || Type == PieceType::Rook || Type == PieceType::Queen,
        "Invalid piece type.");

    Bitboard disambiguationMask = 0xFFFFFFFFFFFFFFFFULL;
    Square from, to;

    // Reading the file/rank is not so easy due to disambiguation. For instance, in the move Qe1, the to square is e1. However,
    // in the move Qh4e1, the to square is also e1, but if we were to just blindly read the first square we see as the to square,
    // then we would read h4 as the to square, which is incorrect.
    //
    // We read the first file/rank we see into the file/rank variables. If we see another file/rank, then we know that the first
    // file/rank we read is disambiguation information. This is why it is necessary to have an InvalidFileOrRank value.
    constexpr uint8_t InvalidFileOrRank = 8;
    uint8_t file = InvalidFileOrRank;
    uint8_t rank = InvalidFileOrRank;

    if (isFileChar(stream.peek())) {
        file = stream.nextUnsafe() - 'a';
    }
    if (isRankChar(stream.peek())) {
        rank = stream.nextUnsafe() - '1';
    }

    // Captures are denoted by an 'x' character.
    bool isCapture = (stream.peek() == 'x');
    if (isCapture) {
        stream.skipUnsafe();
    }

    uint8_t toFile, toRank;
    if (isFileChar(stream.peek())) { // The previous file/rank was disambiguation information.

        toFile = stream.nextUnsafe() - 'a';

        if (!isRankChar(stream.peek())) {
            throw InvalidPgnException(
                std::format("Expected rank character in {} move, got '{}' instead.", PieceTypeNamespace::name(Type),
                    stream.peek()));
        }
        toRank = stream.nextUnsafe() - '1';

        // If we have disambiguation information for both the file and rank, then we know the from square right away.
        //
        // If we have disambiguation information for either the file or rank, then we have to use the disambiguation mask to find
        // the from square.
        if (file != InvalidFileOrRank && rank != InvalidFileOrRank) {
            from = Square(file, rank);
        } else if (file != InvalidFileOrRank) {
            disambiguationMask &= (0x0101010101010101ULL << file);
        } else if (rank != InvalidFileOrRank) {
            disambiguationMask &= (0xFFULL << (rank * 8));
        }

    } else { // The previous file/rank was the to square.

        toFile = file;
        toRank = rank;

    }

    to = Square(toFile, toRank);

    // Remove the captured piece.
    if (isCapture) {
        board.removePiece(board.pieceAt(to), to);
    }

    // Find the from square, if it is not already found.
    if (!from.isValid()) {
        Bitboard attacks;
        if constexpr (Type == PieceType::Knight) {
            attacks = Bitboards::knightAttacks(to);
        } else if constexpr (Type == PieceType::Bishop) {
            attacks = Bitboards::bishopAttacks(to, board.occupied());
        } else if constexpr (Type == PieceType::Rook) {
            attacks = Bitboards::rookAttacks(to, board.occupied());
        } else if constexpr (Type == PieceType::Queen) {
            attacks = Bitboards::queenAttacks(to, board.occupied());
        }

        Bitboard piece = board.bitboard({ turn, Type }) & attacks & disambiguationMask;

        uint8_t possiblePieces = Intrinsics::popcnt(piece);
        if (possiblePieces > 1) {
            // TODO: This can actually be optimized a lot, as the array can be completely removed. However, ambiguous pinned moves
            //  are kind of rare, so it's not a very big deal. Although would like to optimize this in the future.
            // An array of all piece mobility. Only pinned pieces will have restricted mobility.
            std::array<Bitboard, 64> mobility; // NOLINT(cppcoreguidelines-pro-type-member-init)
            mobility.fill(0xFFFFFFFFFFFFFFFFULL);

            // If there's more than one possible piece, it is possible that one of them is pinned, so we have to check for that.
            // This is a very expensive operation, so we only do it if we have to.
            Bitboard pinned = Bitboards::calculatePins(turn, board, mobility);

            Bitboard pinnedPossiblePieces = piece & pinned;

            // Pinned pieces can only move along the pin ray, so we have to exclude only the pieces that are pinned, and whose pin
            // ray does not contain the to square.
            while (pinnedPossiblePieces) {
                Square pinnedPiece = Intrinsics::bsf(pinnedPossiblePieces);
                pinnedPossiblePieces = Intrinsics::blsr(pinnedPossiblePieces);

                Bitboard pieceMobility = mobility[pinnedPiece];
                if (!(pieceMobility & (1ULL << to))) {
                    // The piece is pinned and cannot move to the to square, so we exclude it.
                    piece &= ~(1ULL << pinnedPiece);
                }
            }

            possiblePieces = Intrinsics::popcnt(piece);
        }

        if (possiblePieces != 1) {
            throw InvalidPgnException(
                std::format("Ambiguous move {} to {}{}. {} possible pieces.", PieceTypeNamespace::name(Type),
                    static_cast<char>('a' + to.file()), static_cast<char>('1' + to.rank()), Intrinsics::popcnt(piece)));
        }

        from = Intrinsics::bsf(piece);
    }

    assert(from.isValid());
    assert(to.isValid());

    // Move the piece.
    board.removePiece({ turn, Type }, from);
    board.addPiece({ turn, Type }, to);
}

// Reads the mate score from the stream as an evaluation score.
//
// Returns 0 if the attribute was invalid.
INLINE int32_t readMateScore(StringStream &stream) {
    // Skip the '#' character.
    stream.skipUnsafe();

    if (stream.peek() == ']') {
        // The attribute was an %eval attribute, but it didn't have a value.
        return 0;
    }

    // Read the number of plies until mate.
    bool isBlackMating = (stream.peek() == '-');
    if (isBlackMating) {
        stream.skipUnsafe();
    }

    // Plies will always be a positive number. The side that is mating is determined by the '-' character, and stored in
    // isBlackMating.
    uint16_t plies = 0;
    while (!stream.isEnd() && CharacterSet::isDigit(stream.peek())) {
        plies *= 10;
        plies += stream.nextUnsafe() - '0';
    }

    // Convert the number of plies to an evaluation score.
    if (isBlackMating) {
        return Score::matedIn(plies);
    } else {
        return Score::mateIn(plies);
    }
}

// Reads the centipawn score from the stream as an evaluation score.
//
// This method does not check if the attribute is valid, and a score of 0 will be returned if the attribute is invalid (this
// happens implicitly, as the score is initialized to 0).
INLINE int32_t readCentipawnScore(StringStream &stream) {
    bool isNegative = (stream.peek() == '-');
    if (isNegative) {
        stream.skipUnsafe();
    }

    int32_t eval = 0;
    while (!stream.isEnd() && CharacterSet::isDigit(stream.peek())) {
        eval *= 10;
        eval += stream.nextUnsafe() - '0';
    }

    if (stream.peek() == '.') {
        stream.skipUnsafe();
    }

    // Read the decimal part of the score. We do this regardless of if there is a decimal part. If there is no decimal part, then
    // this does not read anything, and it just multiplies eval by 100 (this is what we want, since we want to convert the score
    // to centipawns).
    //
    // There will be at most 2 digits in the decimal part, so we can just read 2 digits and ignore the rest.
    for (uint8_t i = 0; i < 2; ++i) {
        eval *= 10;

        if (!stream.isEnd() && CharacterSet::isDigit(stream.peek())) {
            eval += stream.nextUnsafe() - '0';
        }
    }

    if (isNegative) {
        eval = -eval;
    }
    return eval;
}

// Reads a PGN eval attribute. A PGN eval attribute looks like this:
//    [%eval value]
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readEvalAttribute(StringStream &stream, Board &board, BinaryWriter &writer) {
    int32_t eval;
    if (stream.peek() == '#') { // Mate score
        eval = readMateScore(stream);

        // Make sure the attribute was valid.
        if (eval == 0) {
            return;
        }
    } else { // Centipawn score
        eval = readCentipawnScore(stream);
    }

    // Check if we should ignore this position.
    if constexpr (Options::IgnoreMatePositions) { // NOLINT
        if (Score::isMate(eval)) {
            return;
        }
    }
    if constexpr (Options::IgnoreDrawPositions) { // NOLINT
        if (eval == Score::Draw) {
            return;
        }
    }
    if constexpr (Options::IgnoreBlackToMovePositions) { // NOLINT
        if (board.turn() == Color::Black) {
            return;
        }
    }

    board.eval() = eval;
    writer.writeBoard(board);
}

// Reads a PGN comment attribute. A PGN comment attribute looks like this:
//    [%name value]
// I'm pretty sure that these are not actually part of the PGN standard, but Lichess uses them to store Stockfish evaluations.
// If the attribute is a Stockfish evaluation, then the function writes the evaluation to the output file.
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readCommentAttribute(StringStream &stream, Board &board, BinaryWriter &writer) {
    // Skip the '[' character.
    stream.skipUnsafe();

    constexpr const char *EvalAttribute = "%eval ";
    if (!stream.nextEquals(EvalAttribute)) {
        // The attribute was not an %eval attribute.
        return;
    }

    readEvalAttribute(stream, board, writer);

    // Skip the ']' character.
    if (stream.peek() != ']') {
        throw InvalidPgnException(std::format("Expected ']' after %eval attribute, got '{}' instead.", stream.peek()));
    }
    stream.skipUnsafe();
}

// Reads a PGN comment, if there is one. A PGN comment is a string enclosed in curly braces. These comments contain the Stockfish
// evaluation of the position after the move. If the comment contains an evaluation, then the function writes the evaluation to
// the output file.
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void maybeReadComment(StringStream &stream, Board &board, BinaryWriter &writer) {
    if (stream.peek() != '{') {
        // There is no comment.
        return;
    }
    stream.skipUnsafe();

    while (stream.peek() != '}') {
        // Lichess stores the Stockfish evaluation in a comment like this:
        //     [%eval 0.00]
        if (stream.peek() == '[') {
            readCommentAttribute(stream, board, writer);
        } else {
            stream.skipUnsafe();
        }
    }

    // Skip the '}' character.
    stream.skipUnsafe();
}

// Reads a SAN (Standard Algebraic Notation) move.
//
// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readSan(StringStream &stream, Color turn, Board &board, BinaryWriter &writer) {
    // After the move, the board will be in the opposite turn.
    board.turn() = ~turn;

    // Piece is either an uppercase letter representing the piece, or the file of the pawn.
    char piece = stream.next();

    // Make the move.
    // @formatter:off
    switch (piece) {
        case 'N': makePieceSanMove<PieceType::Knight>(stream, turn, board); break;
        case 'B': makePieceSanMove<PieceType::Bishop>(stream, turn, board); break;
        case 'R': makePieceSanMove<PieceType::Rook>(stream, turn, board); break;
        case 'Q': makePieceSanMove<PieceType::Queen>(stream, turn, board); break;
        case 'K': makePieceSanMove<PieceType::King>(stream, turn, board); break;
        case 'O': makeCastleSanMove(stream, turn, board); break;

        case 'a':
        case 'b':
        case 'c':
        case 'd':
        case 'e':
        case 'f':
        case 'g':
        case 'h': makePawnSanMove(stream, piece - 'a', turn, board); break;

        default: throw InvalidPgnException(std::format("Invalid piece {}.", piece));
    }
    // @formatter:on

    // Ignore checks/mate symbols.
    if (stream.peek() == '+' || stream.peek() == '#') {
        stream.skipUnsafe();
    }
    stream.skipWhitespace();

    // Some moves may have symbols denoting if the move was an inaccuracy, mistake, blunder, etc... We can ignore these.
    while (!stream.isEnd() && (stream.peek() == '!' || stream.peek() == '?')) {
        stream.skipUnsafe();
    }
    stream.skipWhitespace();

    // Read the comment, if there is one.
    maybeReadComment(stream, board, writer);
}

// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readMove(StringStream &stream, Board &board, BinaryWriter &writer) {
    // Skip the move number.
    do {
        stream.skipUnsafe();
    } while (!stream.isEnd() && CharacterSet::isDigit(stream.peek()));

    stream.skipWhitespace();

    uint8_t dotCount = 0;
    while (stream.peek() == '.') {
        stream.skipUnsafe();
        dotCount++;
    }

    stream.skipWhitespace();
    if (dotCount == 1) { // White and maybe black move

        readSan(stream, Color::White, board, writer);

        stream.skipWhitespace();
        if (!CharacterSet::isAlpha(stream.peek())) {
            // Black move is missing (this is still a valid PGN).
            return;
        }

        readSan(stream, Color::Black, board, writer);

        stream.skipWhitespace();

    } else if (dotCount == 3) { // Black move

        readSan(stream, Color::Black, board, writer);

        stream.skipWhitespace();

    } else {
        throw InvalidPgnException(std::format("Invalid number of dots after move number: {} dots.", dotCount));
    }
}

// Checks if the game ended (denoted by a result like 1-0, 0-1, 1/2-1/2, or *). If the game ended, then the function returns true.
//
// Throws an InvalidPgnException if the PGN is invalid.
// Returns true if the game ended.
INLINE bool maybeReadGameEnd(StringStream &stream) {
    constexpr const char *Results[] = {
        "1-0",
        "0-1",
        "1/2-1/2",
        "*"
    };

    // Unfortunately, GCC for some reason is not smart enough to unroll a loop over the Results array (even with -O3), so we have
    // to do it manually (clang is smart enough to unroll it!).
    if (stream.nextEquals(Results[0])) {
        stream.skipWhitespace();
        return true;
    }

    if (stream.nextEquals(Results[1])) {
        stream.skipWhitespace();
        return true;
    }

    if (stream.nextEquals(Results[2])) {
        stream.skipWhitespace();
        return true;
    }

    if (stream.nextEquals(Results[3])) {
        stream.skipWhitespace();
        return true;
    }

    return false;
}

// Throws an InvalidPgnException if the PGN is invalid.
INLINE void readAllMoves(StringStream &stream, Board &board, BinaryWriter &writer) {
    while (!stream.isEnd()) {
        // Check if the game ended.
        if (maybeReadGameEnd(stream)) {
            return;
        }

        readMove(stream, board, writer);
    }
}

} // namespace


void Parser::readGame(StringStream &stream, BinaryWriter &writer) {
    stream.skipWhitespace();

    if (stream.isEnd()) {
        return;
    }

    uint64_t beforePos = stream.pos();

    if (stream.peek() != '[' && !CharacterSet::isDigit(stream.peek())) {
        throw InvalidPgnException(std::format("Expected a tag or move number, got '{}' instead.", stream.peek()));
    }

    // Skip all tags.
    skipAllTags(stream);

    // Read all moves.
    Board board = Board::startingPosition;

    readAllMoves(stream, board, writer);

    // Prevent infinite loops where the parser doesn't advance, caused by parser bugs.
    if (stream.pos() == beforePos) {
        throw InvalidPgnException("Failed to parse game.");
    }
}

} // namespace PgnParser
