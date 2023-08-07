import sys
import torch
import chess
import dataset
import network
import training
import numpy as np
from dataset import ChessDataset
from training import train
from weights_vis import visualize_weights


def load_net(path: str):
    network.net.load_state_dict(torch.load(path))
    print(f"Loaded network from {path}")


def load_ckpt(path: str):
    checkpoint = torch.load(path)

    epoch = checkpoint["epoch"]
    network.net.load_state_dict(checkpoint["model_state_dict"])

    training.start_epoch = epoch
    training.optimizer = torch.optim.Adam(network.net.parameters(), lr=training.LEARNING_RATE)
    training.optimizer.load_state_dict(checkpoint["optimizer_state_dict"])
    training.loss_fn = checkpoint["loss_fn"]

    print(f"Loaded checkpoint from {path}")
    print(f"    Epoch: {epoch + 1}")


def evaluate(fen: str):
    board = chess.Board(fen)
    board_data = dataset.board_to_data(board)

    board_tensor = torch.tensor(board_data, dtype=torch.float32)
    board_tensor = board_tensor.to(network.device)

    score = network.net(board_tensor).item()
    print(f"Evaluation: {score:.2f}")


def save_bin(path: str):
    state_dict = network.net.state_dict()

    with open(path, "wb+") as output:
        for key in state_dict:
            tensor = state_dict[key]
            array = tensor.cpu().flatten().numpy()
            output.write(array.tobytes())

            print(f"Saving {key} ({np.size(array)} elements)")

    print(f"Saved binary to {path}")


def load_dataset(path: str):
    dataset.ds = ChessDataset(path)
    print(f"Loaded dataset with {len(dataset.ds)} examples")


def print_example(index: int):
    if dataset is None:
        raise Exception("No dataset loaded")

    if index >= len(dataset.ds):
        raise Exception(f"Index {index} is out of bounds (dataset size is {len(dataset.ds)})")

    board_data, score_data = dataset.ds[index]

    board = dataset.data_to_board(board_data)
    score = score_data[0]

    print(f"Example {index}:")
    print(f"    FEN: {board.fen()}")
    print(f"    Eval: {score:.2f}")


def handle_command(command: str):
    if command == "help":
        print("Commands:")
        print("    help                      Show this help message")
        print("    load_net <path>           Load a network")
        print("    load_ckpt <path>          Load a training checkpoint")
        print("    eval <fen>                Evaluate a position")
        print("    train                     Train the network")
        print("    save_bin <path>           Save the network as a .bin file for use in FKTB")
        print("    vis_h1                    Visualize the weights of the first hidden layer")
        print("    load_dataset <path>       Load a dataset")
        print("    print_example <index>     Print an example from the dataset")
        print("    exit, quit                Exit the program")
        return

    if command.startswith("load_net "):
        load_net(command[9:])
        return

    if command.startswith("load_ckpt "):
        load_ckpt(command[10:])
        return

    if command.startswith("eval "):
        evaluate(command[5:])
        return

    if command == "train":
        train()
        return

    if command.startswith("save_bin "):
        save_bin(command[9:])
        return

    if command == "vis_h1":
        visualize_weights(network.net[0].weight)
        return

    if command.startswith("load_dataset "):
        load_dataset(command[13:])
        return

    if command.startswith("print_example "):
        print_example(int(command[14:]))
        return

    if command == "exit" or command == "quit":
        exit(0)

    print(f"Unknown command: {command}")


def cli():
    print("ChessNN CLI")
    print("Type 'help' for a list of commands")

    # If a dataset is provided as a command line argument, load it
    if len(sys.argv) > 1:
        load_dataset(sys.argv[1])

    while True:
        command = input()

        try:
            handle_command(command)
        except Exception as e:
            print(f"Uncaught exception: {e}")
