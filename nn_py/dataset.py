from __future__ import annotations
from typing import Optional
import ctypes
import os
import chess
import numpy as np
from torch.utils.data import Dataset

library: ctypes.CDLL
ds: Optional[ChessDataset] = None


def init():
    global library

    if "LIBCHESS_PATH" not in os.environ:
        raise Exception("LIBCHESS_PATH environment variable is not set")

    library_path = os.path.join(os.environ["LIBCHESS_PATH"], "nn_lib.dll")

    print(f"Loading library from {library_path}")
    library = ctypes.CDLL(library_path)

    library.open_dataset.argtypes = [ctypes.c_char_p]
    library.open_dataset.restype = ctypes.c_void_p

    library.close_dataset.argtypes = [ctypes.c_void_p]
    library.close_dataset.restype = None

    library.get_dataset_size.argtypes = [ctypes.c_void_p]
    library.get_dataset_size.restype = ctypes.c_size_t

    library.get_dataset_item.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p]
    library.get_dataset_item.restype = None


def data_to_board(data: np.ndarray) -> chess.Board:
    board = chess.Board(fen=None)

    for color in chess.COLORS:
        for piece_type in chess.PIECE_TYPES:
            for square in chess.SQUARES:
                index = ((1 - color) * 6 + (piece_type - 1)) * 64 + square
                if data[index] > 0.5:
                    board.set_piece_at(square, chess.Piece(piece_type, color))

    return board


def board_to_data(board: chess.Board) -> np.ndarray:
    data = np.zeros(768, dtype=np.float32)

    for square in chess.SQUARES:
        piece = board.piece_at(square)
        if piece is None:
            continue

        index = ((1 - piece.color) * 6 + (piece.piece_type - 1)) * 64 + square
        data[index] = 1.0

    return data


class ChessDataset(Dataset):
    def __init__(self, path: str):
        self.handle = library.open_dataset(path.encode("utf-8"))
        if self.handle is None:
            raise Exception(f"Failed to open dataset at {path}")

        self.size = library.get_dataset_size(self.handle)
        self.path = path

    def __del__(self):
        library.close_dataset(self.handle)

    def __len__(self) -> int:
        return self.size

    def __getitem__(self, index) -> (np.ndarray, np.ndarray):
        # Board data must be zero-initialized, but score data doesn't have to be
        board_data = np.zeros(768, dtype=np.float32)
        score_data = np.empty(1, dtype=np.float32)
        library.get_dataset_item(self.handle, index, board_data.ctypes.data, score_data.ctypes.data)

        return board_data, score_data
