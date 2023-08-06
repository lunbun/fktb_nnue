import network
import dataset
import training
import torch
from cli import cli


def main():
    torch.manual_seed(training.SEED)

    dataset.init()
    network.init()

    cli()


if __name__ == "__main__":
    main()
