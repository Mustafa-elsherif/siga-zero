"""Learn siga from nothing but its rules: play against oneself, learn from the games, and again.

    python train/learn.py runs/first --hours 6

It can be stopped at any time and goes on from where it was.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import time
from pathlib import Path

import numpy as np
import torch
from boards import batch, read
from net import Net

ROOT = Path(__file__).parents[1]


def main() -> None:
    say = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    say.add_argument("run", type=Path)
    say.add_argument("--hours", type=float, default=6)
    say.add_argument("--games", type=int, default=800, help="games in each round")
    say.add_argument("--looks", type=int, default=160, help="boards looked at for a move that is thought about for long")
    say.add_argument("--steps", type=int, default=500, help="most steps of learning in each round")
    say.add_argument("--rate", type=float, default=0.02)
    say.add_argument("--play", type=Path, default=ROOT / "build" / "play")
    a = say.parse_args()
    a.run.mkdir(parents=True, exist_ok=True)
    torch.manual_seed(1)
    # One thread learns. The others go on playing meanwhile: two that share their work would wait for each other.
    torch.set_num_threads(1)
    luck = np.random.default_rng(1)
    net = Net().to(memory_format=torch.channels_last)
    steps = torch.optim.SGD(net.parameters(), lr=a.rate, momentum=0.9, weight_decay=1e-4)
    log, state = a.run / "log.jsonl", a.run / "state.pt"
    done = 0
    if state.exists():
        kept = torch.load(state, weights_only=True)
        net.load_state_dict(kept["net"])
        steps.load_state_dict(kept["steps"])
        done = kept["round"]
    for g in steps.param_groups:
        g["lr"] = a.rate
    net.eval()
    net.write(a.run / f"{done:03}.net")
    cores = os.cpu_count() or 1

    def play(games: int, looks: int, seed: int, to: Path, threads: int) -> subprocess.Popen[str]:
        said = [a.play, "self", a.run / f"{done:03}.net", str(games), str(looks), str(seed), to]
        return subprocess.Popen(said, stdout=subprocess.PIPE, text=True, env={**os.environ, "THREADS": str(threads)})

    def heard(player: subprocess.Popen[str]) -> dict[str, float]:
        words, _ = player.communicate()
        if player.returncode:
            raise RuntimeError(f"play ended with {player.returncode}")
        said: dict[str, float] = json.loads(words)
        return said

    start = time.time()
    early: subprocess.Popen[str] | None = None
    while time.time() - start < a.hours * 3600:
        began = time.time()
        # The first rounds are played by a network that knows nothing. Short ones will do.
        looks = min(a.looks, 60 + 10 * done)
        file, first = a.run / f"{done:03}.games", a.run / "early.games"
        # A third was played while the last round was being learned from, by the network before this one.
        third = a.games // 3 if cores > 1 else 0
        before = heard(early) if early else None
        said = heard(play(a.games - (third if before else 0), looks, 1000003 * (done + 1), file, cores))
        if before:
            with file.open("ab") as f:
                f.write(first.read_bytes())
        played = time.time() - began
        if third:
            early = play(third, looks, 1000003 * (done + 1) + 500009, first, cores - 1)
        # Learn from the last games only, from more of them as they get better.
        far = min(20, 4 + done // 2)
        seen = np.concatenate([read(a.run / f"{k:03}.games") for k in range(max(0, done + 1 - far), done + 1)])
        for k in range(done + 1 - far):
            (a.run / f"{k:03}.games").unlink(missing_ok=True)
        many = min(a.steps, len(seen) // 512)
        net.train()
        lost = np.zeros(2)
        for _ in range(many):
            boards, shares, results = batch(seen[luck.integers(0, len(seen), 512)], luck)
            x, p, v = torch.from_numpy(boards).to(memory_format=torch.channels_last), torch.from_numpy(shares), torch.from_numpy(results)
            says, thinks = net(x)
            taught = p.sum(1) > 0
            choice = -(p[taught] * torch.log_softmax(says[taught], 1)).sum(1).mean()
            result = ((thinks - v) ** 2).mean()
            steps.zero_grad()
            (choice + 1.5 * result).backward()
            nn_all = torch.nn.utils.clip_grad_norm_(net.parameters(), 5.0)
            if torch.isfinite(nn_all):
                steps.step()
            lost += [choice.item(), result.item()]
        net.eval()
        done += 1
        net.write(a.run / f"{done:03}.net")
        torch.save({"net": net.state_dict(), "steps": steps.state_dict(), "round": done}, state)
        line = {"round": done, "looks": looks, **said, "games": a.games, "choice": round(lost[0] / many, 4), "result": round(lost[1] / many, 4)}
        line |= {"window": len(seen), "played_s": round(played), "learned_s": round(time.time() - began - played)}
        with log.open("a") as f:
            f.write(json.dumps(line) + "\n")
        print(json.dumps(line), flush=True)
    if early:
        early.terminate()


if __name__ == "__main__":
    main()
