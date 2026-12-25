"""What core/play.cpp writes of its games, made into what the network learns from."""

from __future__ import annotations

from pathlib import Path

import numpy as np

SEEN = np.dtype(
    [("mine", "<u4"), ("theirs", "<u4"), ("laid", "i1"), ("chain", "i1"), ("quiet", "i1"), ("result", "i1"),
     ("share", "u1", (126,)), ("who", "u1"), ("none", "u1")]
)  # fmt: skip
BITS = 1 << np.arange(25, dtype=np.uint32)


def turns() -> tuple[np.ndarray, np.ndarray]:
    """The eight ways to turn or mirror a board. `cells[t][i]` is what stands on cell i after turn t; `moves` likewise."""
    cells: list[np.ndarray] = []
    moves: list[list[int]] = []
    grid = np.arange(25).reshape(5, 5)
    ways = [(-1, 0), (0, 1), (1, 0), (0, -1)]
    for t in range(8):
        g = np.rot90(grid, t % 4)
        g = g[:, ::-1] if t > 3 else g
        came = g.ravel()
        # A step of way w on the new board is a step between these two cells of the old one.
        m = [int(x) for x in came]
        for i in range(25):
            for r, c in ways:
                rr, cc = i // 5 + r, i % 5 + c
                if 0 <= rr < 5 and 0 <= cc < 5:
                    a, b = came[i], came[rr * 5 + cc]
                    w = ways.index((b // 5 - a // 5, b % 5 - a % 5))
                else:
                    # Beyond the edge. Any way that is beyond the edge for the old cell will do: none is ever allowed.
                    w = next(k for k, (r2, c2) in enumerate(ways) if not (0 <= came[i] // 5 + r2 < 5 and 0 <= came[i] % 5 + c2 < 5))
                m.append(25 + 4 * int(came[i]) + w)
        m.append(125)
        cells.append(came)
        moves.append(m)
    return np.array(cells), np.array(moves)


CELLS, MOVES = turns()


def read(path: Path) -> np.ndarray:
    return np.fromfile(path, dtype=SEEN)


def planes(b: np.ndarray) -> np.ndarray:
    """The same eight sheets as `look` in core/net.hpp."""
    x = np.zeros((len(b), 8, 25), np.float32)
    x[:, 0] = (b["mine"][:, None] & BITS) > 0
    x[:, 1] = (b["theirs"][:, None] & BITS) > 0
    x[:, 2, 12] = 1
    x[:, 3] = ((24 - b["laid"]) / 24)[:, None]
    x[:, 4] = ((b["laid"] < 24) & (b["laid"] % 2 == 1))[:, None]
    x[:, 5] = b["chain"][:, None] == np.arange(25)
    x[:, 6] = (b["quiet"] / 50)[:, None]
    x[:, 7] = 1
    return x


def batch(b: np.ndarray, luck: np.random.Generator) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Sheets, shares of the choices and results, each board turned or mirrored by chance."""
    t = luck.integers(0, 8, len(b))
    x = np.take_along_axis(planes(b), CELLS[t][:, None, :], 2).reshape(-1, 8, 5, 5)
    p = np.take_along_axis(b["share"], MOVES[t], 1).astype(np.float32)
    return x, p / np.maximum(p.sum(1, keepdims=True), 1), b["result"].astype(np.float32)
