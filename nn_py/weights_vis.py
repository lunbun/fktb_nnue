import PIL
import PIL.Image
import torch


def value_to_color(x: float):
    # -1.0 -> black
    # 0.0 -> grey
    # 1.0 -> white

    x = max(-1.0, min(1.0, x))
    x = (x + 1.0) / 2.0
    return int(x * 255), int(x * 255), int(x * 255)


def visualize_weights_section(weights: torch.Tensor, image: PIL.Image, offset_x: int, offset_y: int):
    # There should be 768 weights, as we have 12 * 64 = 768 input neurons
    #
    # We should group weights into 8x8 sections, as that is the size of a chess board, and it will show how each piece
    # type is weighted for each square

    # Make sure the weights are the correct size
    if weights.shape[0] != 768:
        raise ValueError("Section weights are not the correct size")

    weights = weights.reshape((2, 6, 8, 8))
    for side in range(2):
        for piece_type in range(6):
            for rank in range(8):
                for file in range(8):
                    x = offset_x + side * 8 + file
                    y = offset_y + piece_type * 8 + rank

                    color = value_to_color(weights[side][piece_type][rank][file])
                    image.putpixel((x, y), color)


def visualize_weights(weights: torch.Tensor):
    # Each output neuron has a section of the image for it's input weights (each weight is a single pixel)
    output_width = 8  # Number of sections per row
    output_height = 4  # Number of sections per column

    weights_width = 16  # Width of each section
    weights_height = 48  # Height of each section

    weights_spacing = 1  # Spacing between each section (in pixels)
    spacing_color = (181, 59, 59)  # Color of the spacing between each section

    # Make sure width/height are correct
    if output_width * output_height != weights.shape[0]:
        raise ValueError("Output weights are not the correct size")
    if weights_width * weights_height != weights.shape[1]:
        raise ValueError("Input weights are not the correct size")

    # Create the image
    image = PIL.Image.new(mode="RGB", size=(output_width * (weights_width + weights_spacing) - weights_spacing,
                                            output_height * (weights_height + weights_spacing) - weights_spacing),
                          color=spacing_color)

    for i in range(output_width):
        for j in range(output_height):
            weights_section = weights[i * output_height + j]
            offset_x = i * (weights_width + weights_spacing)
            offset_y = j * (weights_height + weights_spacing)
            visualize_weights_section(weights_section, image, offset_x, offset_y)

    image.show()

