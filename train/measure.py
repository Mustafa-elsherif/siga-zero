"""Measure what was learned, and write it down for the page and the documents.

    python train/measure.py runs/first --ages 0 2 5 10 20 40 60 --games 80

Networks of several ages play each other and three players that learned nothing. Ratings are fitted to all the results
together. Each network also sits an exam on endings whose truth is known.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from boards import CELLS, SEEN

ROOT = Path(__file__).parents[1]
PLAIN = ["chance", "greedy4", "rollout800"]


def ratings(names: list[str], games: list[dict[str, float]], fixed: str) -> dict[str, tuple[float, float]]:
    """Elo of each, and how unsure it is (one standard error), with `fixed` at nought."""
    index = {n: k for k, n in enumerate(names)}
    r = np.zeros(len(names))
    # A half game even against everyone keeps a player that lost every time from falling without end.
    tables = [(index[str(g["a"])], index[str(g["b"])], g["won"] + g["even"] / 2 + 0.25, g["won"] + g["even"] + g["lost"] + 0.5) for g in games]
    k = np.log(10) / 400
    hessian = np.eye(len(names))
    for _ in range(200):
        grad, hessian = np.zeros(len(names)), np.eye(len(names)) * 1e-9
        for a, b, score, n in tables:
            p = 1 / (1 + 10 ** ((r[b] - r[a]) / 400))
            d = np.zeros(len(names))
            d[a], d[b] = 1, -1
            grad += d * k * (score - n * p)
            hessian += np.outer(d, d) * k * k * n * p * (1 - p)
        keep = [i for i in range(len(names)) if i != index[fixed]]
        step = np.linalg.solve(hessian[np.ix_(keep, keep)], grad[keep])
        r[keep] += np.clip(step, -200, 200)
        if np.abs(step).max() < 1e-6:
            break
    keep = [i for i in range(len(names)) if i != index[fixed]]
    spread = np.zeros(len(names))
    spread[keep] = np.sqrt(np.diag(np.linalg.inv(hessian[np.ix_(keep, keep)])))
    return {n: (float(r[i]), float(spread[i])) for n, i in index.items()}


def main() -> None:
    say = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    say.add_argument("run", type=Path)
    say.add_argument("--ages", type=int, nargs="+", required=True, help="networks to measure, by round")
    say.add_argument("--games", type=int, default=80, help="games of each pair")
    say.add_argument("--looks", type=int, default=200)
    say.add_argument("--play", type=Path, default=ROOT / "build" / "play")
    a = say.parse_args()

    def ask(*words: object) -> list[dict[str, float]]:
        out = subprocess.check_output([a.play, *map(str, words)], text=True, cwd=ROOT)
        return [json.loads(line) for line in out.splitlines()]

    nets = {f"{k:03}": a.run / f"{k:03}.net" for k in a.ages}

    def path(name: str) -> object:
        return nets.get(name, name)

    def kept(marks: list[dict[str, float]]) -> float:
        return round(float(np.average([x["kept"] for x in marks], weights=[x["asked"] for x in marks])), 4)

    order = list(nets)
    # Each meets the two before it, the plain players and the oldest.
    pairs = [(y, x) for i, y in enumerate(order) for x in order[max(0, i - 2) : i]]
    pairs += [(n, p) for n in order for p in PLAIN] + [("greedy4", "chance"), ("rollout800", "chance"), ("rollout800", "greedy4")]
    played = a.run / "matches.jsonl"
    games = [json.loads(x) for x in played.read_text().splitlines()] if played.exists() else []
    known = {(g["a"], g["b"], g["looks"]) for g in games}
    for n, (x, y) in enumerate(pairs):
        if (x, y, a.looks) in known:
            continue
        g = ask("match", path(x), path(y), a.games, a.looks, 9000 + n)[0] | {"a": x, "b": y}
        games.append(g)
        print(json.dumps(g), flush=True)
        with played.open("a") as f:
            f.write(json.dumps(g) + "\n")
    names = [*PLAIN, *order]
    rated = ratings(names, [g for g in games if g["a"] in names and g["b"] in names and g["looks"] == a.looks], "chance")

    log = [json.loads(x) for x in (a.run / "log.jsonl").read_text().splitlines()]
    so_far = np.cumsum([0, *(x["games"] for x in log)])
    empty = np.zeros(1, SEEN)
    empty["chain"] = -1
    ages = []
    with tempfile.TemporaryDirectory() as tmp:
        empty.tofile(f"{tmp}/empty")
        for k, (name, net) in zip(a.ages, nets.items(), strict=True):
            subprocess.check_call([a.play, "judge", net, f"{tmp}/empty", f"{tmp}/out"])
            said = np.fromfile(f"{tmp}/out", "<f4")
            want = np.exp(said[:25] - said[:25].max()) * (np.arange(25) != 12)
            want = np.mean([want[c] for c in CELLS], 0)
            glance, think = ask("exam", net, "tables/7.bin", 7, 1, 4000), ask("exam", net, "tables/7.bin", 7, a.looks, 2000)
            ages.append(
                {
                    "round": k,
                    "games": int(so_far[k]),
                    "rating": round(rated[name][0]),
                    "unsure": round(rated[name][1]),
                    "glance": kept(glance),
                    "think": kept(think),
                    "by_chance": round(float(np.average([x["by_chance"] for x in glance])), 4),
                    "first": [round(float(x), 4) for x in want / want.sum()],
                }
            )
            print(json.dumps(ages[-1]), flush=True)
    last = log[-10:]
    # `rounds` ends with the games of the last ten rounds: who won, by who laid first.
    out = {
        "looks": a.looks,
        "ages": ages,
        "plain": {p: round(rated[p][0]) for p in PLAIN},
        "sides": {k: round(float(np.mean([x[k] for x in last])), 3) for k in ("first", "even", "second")},
        "endings": [json.loads(x) for x in (ROOT / "docs" / "endings.jsonl").read_text().splitlines()],
    }
    (ROOT / "docs" / "measured.json").write_text(json.dumps(out, indent=1) + "\n")


if __name__ == "__main__":
    main()
