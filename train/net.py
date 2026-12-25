"""The network of core/net.hpp, in torch, and how its numbers are written down for the engine to read."""

from __future__ import annotations

from pathlib import Path
from typing import cast

import numpy as np
import torch
from torch import Tensor, nn

PLANES, WIDE, DEEP, HEAD, THINK, MOVES = 8, 32, 4, 4, 32, 126


class Layer(nn.Module):
    """A convolution whose sums are kept even while learning. The engine is given the two made into one."""

    def __init__(self, a: int, b: int) -> None:
        super().__init__()
        self.conv = nn.Conv2d(a, b, 3, padding=1, bias=False)
        self.even = nn.BatchNorm2d(b)

    def forward(self, x: Tensor) -> Tensor:
        out: Tensor = self.even(self.conv(x))
        return out

    def flat(self) -> list[Tensor]:
        mean, spread = self.even.running_mean, self.even.running_var
        assert mean is not None and spread is not None
        by = self.even.weight / torch.sqrt(spread + self.even.eps)
        return [(self.conv.weight * by[:, None, None, None]).permute(2, 3, 1, 0), self.even.bias - mean * by]


class Net(nn.Module):
    def __init__(self) -> None:
        super().__init__()
        self.first = Layer(PLANES, WIDE)
        self.body = nn.ModuleList(nn.ModuleList([Layer(WIDE, WIDE), Layer(WIDE, WIDE)]) for _ in range(DEEP))
        self.cell, self.stop = nn.Linear(WIDE, 5), nn.Linear(WIDE, 1)
        self.thin, self.think, self.value = nn.Linear(WIDE, HEAD), nn.Linear(25 * HEAD, THINK), nn.Linear(THINK, 1)

    def pairs(self) -> list[tuple[Layer, Layer]]:
        return [cast(tuple[Layer, Layer], tuple(cast(nn.ModuleList, pair))) for pair in self.body]

    def forward(self, x: Tensor) -> tuple[Tensor, Tensor]:
        """Boards of (n, PLANES, 5, 5) to (n, MOVES) before they are made into shares, and (n,) from -1 to 1."""
        a = torch.relu(self.first(x))
        for one, two in self.pairs():
            a = torch.relu(a + two(torch.relu(one(a))))
        a = a.flatten(2).transpose(1, 2)
        five = self.cell(a)
        policy = torch.cat([five[:, :, 0], five[:, :, 1:].flatten(1), self.stop(a.mean(1))], 1)
        value = self.value(torch.relu(self.think(torch.relu(self.thin(a)).flatten(1))))
        return policy, torch.tanh(value[:, 0])

    def numbers(self) -> np.ndarray:
        """In the order in which core/net.hpp reads them."""
        out: list[Tensor] = self.first.flat()
        for one, two in self.pairs():
            out += one.flat() + two.flat()
        for full in (self.cell, self.stop, self.thin, self.think, self.value):
            out += [full.weight.T, full.bias]
        return np.concatenate([t.detach().numpy().ravel() for t in out]).astype("<f4")

    def write(self, path: Path) -> None:
        self.numbers().tofile(path)
