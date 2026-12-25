"""Lay the dug sand of ground.cpp over a photograph of real sand, and cut out the stones.

    python blend.py WORK OUT

The photograph is a slope of ripples at Dakhla, taken from standing height. Sand is flat enough for a picture of it to be
taken again from another place by arithmetic, so it is first seen from where the board is seen.
"""

from __future__ import annotations

import sys
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).parent
WIDE, HIGH, PITCH, HALF, UP = 2000, 1700, 0.785398, 0.30543, 8.7
STONE = 640  # a stone is drawn twice as fine, on a square of 320 about the middle


def eye(wide: int, high: int, pitch: float, half: float, up: float, back: float) -> np.ndarray:
    """From a place on the ground (x to the right, y away, 1) to a place in the picture."""
    f = high / 2 / np.tan(half)
    c, s = np.cos(pitch), np.sin(pitch)
    # to the right, down, and away from the eye, of a point (x, y) of the ground
    to = np.array([[1, 0, 0], [0, -s, up * c - back * s], [0, c, up * s + back * c]])
    return np.array([[f, 0, wide / 2], [0, f, high / 2], [0, 0, 1]]) @ to


def light(picture: np.ndarray) -> np.ndarray:
    return (picture.astype(np.float32) / 255) ** 2.2


def ink(light: np.ndarray) -> np.ndarray:
    return (np.clip(light, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)


def main() -> None:
    work, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    ours = eye(WIDE, HIGH, PITCH, HALF, UP, UP)
    photo = cv2.imread(str(HERE / "dakhla.jpg"))[:, :, ::-1]
    h, w = photo.shape[:2]
    # The ripples close by are 3.7 times as wide as those far off: the camera looked 32 degrees down.
    tall = UP / 1.55
    theirs = eye(w, h, 0.566, 0.349, tall, 0.80 * tall + 0.49 * UP)
    real = light(cv2.warpPerspective(photo, ours @ np.linalg.inv(theirs), (WIDE, HIGH), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REFLECT))

    dug = np.fromfile(work / "sand.f", "<f4").reshape(HIGH, WIDE, 4)[..., :3]
    # Level sand in the sun is as bright in one as in the other.
    seen = dug.sum(2) > 0
    near = cv2.erode(seen.astype(np.uint8), np.ones((61, 61))) > 0
    level = np.median(dug[near & (dug[..., 0] > 0.2)], 0)
    sunny = np.median(real[(real[..., 0] > np.quantile(real[..., 0], 0.45))], 0)
    gain = 0.95 * sunny / level
    dug = dug * gain

    # Where the hand stopped: over about a third of the way between two eyes, and not in a straight line.
    y, x = np.mgrid[0:HIGH, 0:WIDE].astype(np.float32)
    g = np.linalg.inv(ours) @ np.stack([x.ravel(), y.ravel(), np.ones(x.size, np.float32)])
    gx, gy = (g[0] / g[2]).reshape(HIGH, WIDE), (g[1] / g[2]).reshape(HIGH, WIDE)
    luck = np.random.default_rng(5)
    rough = sum(
        cv2.resize(luck.normal(size=(int(9 * 2**k), int(10 * 2**k))).astype(np.float32), (WIDE, HIGH), interpolation=cv2.INTER_CUBIC) * 0.13 / 1.6**k
        for k in range(5)
    )
    far = 3.78 - (np.abs(gx) ** 3.2 + np.abs(gy) ** 3.2) ** (1 / 3.2) + rough
    a = np.clip(far / 0.34, 0, 1)
    a = (a * a * (3 - 2 * a) * cv2.GaussianBlur(near.astype(np.float32), (0, 0), 6))[..., None]
    whole = real * (1 - a) + dug * a
    cv2.imwrite(str(out / "ground.webp"), ink(whole)[:, :, ::-1], [cv2.IMWRITE_WEBP_QUALITY, 82])
    cv2.imwrite(str(work / "ground.png"), ink(whole)[:, :, ::-1])

    # Each stone, and the shade it throws: black, as much of it as light is missing.
    row = []
    for k in range(8):
        with_, without = np.fromfile(work / f"stone{k}.f", "<f4").reshape(2, STONE, STONE, 4)
        rock = with_[..., 3:]
        bare = np.maximum(without[..., :3], 1e-3)
        less = cv2.GaussianBlur(np.clip((with_[..., :3] / bare).mean(2), 0, 1), (0, 0), 1.6)[..., None]
        # Ink is not light: a black of so much, laid over a picture, leaves (1 - a) of the ink, so the shade is given as ink.
        shade = np.where(less < 0.97, 1 - less ** (1 / 2.2), 0) * (1 - rock)
        # A stone does not reach the next eyes. What seems to change there is chance.
        yy, xx = np.mgrid[0:STONE, 0:STONE] - STONE / 2
        shade *= np.clip((1.25 - np.hypot(xx / 200, yy / 165)) / 0.2, 0, 1)[..., None]
        cover = rock + shade
        colour = ink(with_[..., :3] * gain) * (rock / np.maximum(cover, 1e-4))
        cut = np.dstack([colour[..., ::-1], cover * 255]).clip(0, 255).astype(np.uint8)
        row.append(cv2.resize(cut, (STONE // 2, STONE // 2), interpolation=cv2.INTER_AREA)[20:300, 20:300])
    sheet = np.concatenate([np.concatenate(row[:4], 1), np.concatenate(row[4:], 1)], 0)
    cv2.imwrite(str(out / "stones.webp"), sheet, [cv2.IMWRITE_WEBP_QUALITY, 88])
    cv2.imwrite(str(work / "stones.png"), sheet)


if __name__ == "__main__":
    main()
