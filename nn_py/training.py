from typing import Final, Optional
import dataset
import network
import wandb
import os
import numpy as np
from torch.utils.data import Subset, DataLoader, RandomSampler
import torch

LEARNING_RATE: Final[float] = 0.001
BATCH_SIZE: Final[int] = 64
EPOCHS: Final[int] = 10
SEED: Final[int] = 1
LOG_INTERVAL: Final[int] = 1000

start_epoch = 0
loss_fn: torch.nn.Module
optimizer: torch.optim.Optimizer


def init():
    global start_epoch, loss_fn, optimizer
    start_epoch = 0
    loss_fn = torch.nn.MSELoss()
    optimizer = torch.optim.Adam(network.net.parameters(), lr=LEARNING_RATE)


# Logs the current training log info
def log_training(index: int, dl: DataLoader, dataset_size: int, total_loss_since_last_log: float):
    # Calculate average loss
    average_loss = total_loss_since_last_log / LOG_INTERVAL

    # Log to wandb and console
    dataset_index = min(index * BATCH_SIZE, dataset_size)
    percentage = index / len(dl) * 100

    wandb.log({"train_loss": average_loss})
    print(f"    [{dataset_index}/{dataset_size} ({percentage:.0f}%)]        Average loss: {average_loss:.4f}")


def train_loop(dl: DataLoader, dataset_size: int):
    network.net.train()

    total_loss_since_last_log = 0

    for index, (board, score) in enumerate(dl):
        if index % LOG_INTERVAL == 0 and index > 0:
            log_training(index, dl, dataset_size, total_loss_since_last_log)
            total_loss_since_last_log = 0

        # Move data to device
        board = board.to(network.device)
        score = score.to(network.device)

        # Compute prediction and loss
        pred = network.net(board)
        loss = loss_fn(pred, score)

        # Backpropagation
        optimizer.zero_grad()
        loss.backward()
        optimizer.step()

        total_loss_since_last_log += loss.item()


def test_loop(dl: DataLoader):
    network.net.eval()

    total_loss = 0
    with torch.no_grad():
        for index, (board, score) in enumerate(dl):
            # Move data to device
            board = board.to(network.device)
            score = score.to(network.device)

            # Compute prediction and loss
            pred = network.net(board)
            loss = loss_fn(pred, score).item()

            total_loss += loss

    average_loss = total_loss / len(dl)
    wandb.log({"test_loss": average_loss})
    print(f"Average test loss: {average_loss:.4f}")


def save_checkpoint(epoch: int, file: str):
    path = os.path.join(wandb.run.dir, file)
    torch.save({
        "epoch": epoch,
        "model_state_dict": network.net.state_dict(),
        "optimizer_state_dict": optimizer.state_dict(),
        "loss_fn": loss_fn
    }, path)
    wandb.save(file)
    print(f"Saved checkpoint to {path}")


def save_model(file: str):
    path = os.path.join(wandb.run.dir, file)
    torch.save(network.net.state_dict(), path)
    wandb.save(file)
    print(f"Saved model to {path}")


def train():
    global loss_fn, optimizer

    if dataset.ds is None:
        raise Exception("No dataset loaded")

    dataset_size = len(dataset.ds)

    train_set = Subset(dataset.ds, np.arange(0, dataset_size * 9 // 10))
    test_set = Subset(dataset.ds, np.arange(dataset_size * 9 // 10, dataset_size))

    train_size = len(train_set)
    test_size = len(test_set)

    print(f"Training on {train_size} examples, testing on {test_size} examples")

    train_loader = DataLoader(train_set, batch_size=BATCH_SIZE, sampler=RandomSampler(train_set))
    test_loader = DataLoader(test_set, batch_size=BATCH_SIZE, sampler=RandomSampler(test_set))

    wandb.init(project="chess-nn", config={
        "learning_rate": LEARNING_RATE,
        "batch_size": BATCH_SIZE,
        "start_epoch": start_epoch + 1,
        "epochs": EPOCHS,
        "seed": SEED,
        "dataset": dataset.ds.path,
        "log_interval": LOG_INTERVAL
    })

    wandb.watch(network.net, log_freq=LOG_INTERVAL)

    for i in range(start_epoch, EPOCHS):
        print(f"Epoch {i + 1}:")
        print("-------------------------------")

        train_loop(train_loader, train_size)
        test_loop(test_loader)

        save_checkpoint(i, f"epoch_{i + 1}.ckpt")

    save_model("final.pt")

    wandb.finish()
