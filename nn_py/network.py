from typing import Final
import torch
import training

INPUT_COUNT: Final[int] = 768

net: torch.nn.Module
device: torch.device


def init():
    global net, device

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"Using {device} device")

    net = torch.nn.Sequential(
        torch.nn.Linear(INPUT_COUNT, 64),
        torch.nn.ReLU(),
        torch.nn.Linear(64, 32),
        torch.nn.ReLU(),
        torch.nn.Linear(32, 16),
        torch.nn.ReLU(),
        torch.nn.Linear(16, 8),
        torch.nn.ReLU(),
        torch.nn.Linear(8, 1)
    )
    net.to(device)

    training.init()
