"""What the engine computes is what torch computes, and turning a board turns what can be done on it."""

import subprocess
import sys
from pathlib import Path

import numpy as np
import torch

ROOT = Path(__file__).parents[1]
sys.path.insert(0, str(ROOT / "train"))
from boards import BITS, CELLS, MOVES, SEEN, planes, read  # noqa: E402
from net import Net  # noqa: E402

PLAY = ROOT / "build" / "play"


def games(tmp_path: Path, net: Net) -> np.ndarray:
    net.eval().write(tmp_path / "a.net")
    subprocess.check_call([PLAY, "self", tmp_path / "a.net", "3", "40", "5", tmp_path / "a.games"])
    return read(tmp_path / "a.games")


def test_the_engine_and_torch_agree(tmp_path):
    torch.manual_seed(3)
    net = Net()
    net.train()
    for _ in range(3):  # so that the sums kept even are not those of the start
        net(torch.randn(64, 8, 5, 5) * 2 + 0.3)
    b = games(tmp_path, net)[::7]
    b.tofile(tmp_path / "b.games")
    subprocess.check_call([PLAY, "judge", tmp_path / "a.net", tmp_path / "b.games", tmp_path / "out"])
    said = np.fromfile(tmp_path / "out", "<f4").reshape(len(b), 127)
    with torch.no_grad():
        policy, value = net(torch.from_numpy(planes(b).reshape(-1, 8, 5, 5)))
    assert np.abs(said[:, :126] - policy.numpy()).max() < 1e-3
    assert np.abs(said[:, 126] - value.numpy()).max() < 1e-3


def allowed(mine: int, theirs: int, chain: int) -> set[int]:
    """The rules said again in the plainest way, for stones that move."""
    out = set()
    at = lambda s, r, c: 0 <= r < 5 and 0 <= c < 5 and bool(s >> (5 * r + c) & 1)  # noqa: E731
    for i in range(25):
        if not mine >> i & 1 or (chain >= 0 and i != chain):
            continue
        r, c = divmod(i, 5)
        for w, (a, b) in enumerate([(-1, 0), (0, 1), (1, 0), (0, -1)]):
            rr, cc = r + a, c + b
            if not (0 <= rr < 5 and 0 <= cc < 5) or at(mine | theirs, rr, cc):
                continue
            rest = mine & ~(1 << i)
            takes = any(
                at(theirs, rr + y, cc + x) and (rr + y, cc + x) != (2, 2) and at(rest, rr + 2 * y, cc + 2 * x) for y, x in [(-1, 0), (0, 1), (1, 0), (0, -1)]
            )
            if chain < 0 or takes:
                out.add(25 + 4 * i + w)
    return out | ({125} if chain >= 0 else set())


def test_only_what_is_allowed_is_looked_at_and_turning_keeps_it_allowed(tmp_path):
    torch.manual_seed(4)
    b = games(tmp_path, Net())
    b = b[(b["laid"] == 24) & (b["share"].sum(1) > 0)]
    assert len(b) > 50
    for one in b[:150]:
        assert set(np.flatnonzero(one["share"])) <= allowed(int(one["mine"]), int(one["theirs"]), int(one["chain"]))
        for t in range(8):
            turn = lambda s: int((BITS * ((s & BITS) > 0)[CELLS[t]]).sum())  # noqa: E731, B023
            chain = int(np.flatnonzero(CELLS[t] == one["chain"])[0]) if one["chain"] >= 0 else -1
            assert set(np.flatnonzero(one["share"][MOVES[t]])) <= allowed(turn(one["mine"]), turn(one["theirs"]), chain)


def test_each_turn_is_a_shuffle():
    assert SEEN.itemsize == 140
    for t in range(8):
        assert sorted(CELLS[t]) == list(range(25))
        within = [m for m in MOVES[t] if m < 25 or m == 125 or 0 <= (m - 25) // 4 + (-5, 1, 5, -1)[(m - 25) % 4] < 25]
        assert set(within) >= set(range(25)) | {125}
