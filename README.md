## File Format

The binary file is just a list of board positions and evaluation scores (no headers or anything). The file likely
contains lots of duplicate board positions.

The board will always be from the perspective of the side-to-move. If it is black-to-move, the board will be flipped
vertically, colors will be swapped, and the evaluation score will be negated. Since the board is flipped, the
side-to-move in the file is always white.

Each board position is represented by exactly 28 bytes, including the evaluation score. The first 8 bytes are the
bitboard of all occupied pieces. The bitboard is in big-endian.

For every bit in the occupied bitboard, there is a nibble that represents the piece on that square. The nibble is
encoded as a bitfield as follows:

```
SPPP

S = 1 if the piece is black, 0 if the piece is white
PPP = piece type
    0 = pawn
    1 = knight
    2 = bishop
    3 = rook
    4 = queen
    5 = king
    6 = unused
    7 = unused
```

If there is an odd number of pieces on the board, the last byte will be padded with 0s.

Castling rights and en passant squares are not stored.

After the pieces, there is a 32-bit signed integer representing the evaluation score (in big-endian).
The evaluation score is stored in centipawns as a 32-bit signed integer. Mate scores are stored as the max/negative max
value of the integer (2147483647 and -2147483647 respectively), and the number of plies until mate is subtracted/added
to the score (using negative integer max rather than integer min so that the score can be negated without overflow). The
number of plies until mate will be at most 255, so you can check if a score is a mate score by checking if it is within
the range [-2147483647, -2147483647 + 255] or [2147483647 - 255, 2147483647]. Negative mate scores indicate that white
is getting mated, and positive mate scores indicate that black is getting mated.

If the board position has not used up all 28 bytes, the remaining bytes will be padded with 0s. This is to allow for
random access of board positions in the file.
