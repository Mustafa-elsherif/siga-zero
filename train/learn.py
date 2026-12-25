"""Learn siga from nothing but its rules: play against oneself, learn from the games, and again.

    python train/learn.py runs/first --hours 6

It can be stopped at any time and goes on from where it was.
"""

from __future__ import annotations

import argparse
import json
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
    luck = np.random.default_rng(1)
    net = Net()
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
    start = time.time()
    while time.time() - start < a.hours * 3600:
        began = time.time()
        # The first rounds are played by a network that knows nothing. Short ones will do.
        looks = min(a.looks, 60 + 10 * done)
        said = subprocess.check_output(
            [a.play, "self", a.run / f"{done:03}.net", str(a.games), str(looks), str(1000003 * (done + 1)), a.run / f"{done:03}.games"], text=True
        )
        played = time.time() - began
        # Learn from the last games only, from more of them as they get better.
        far = min(20, 4 + done // 2)
        seen = np.concatenate([read(a.run / f"{k:03}.games") for k in range(max(0, done + 1 - far), done + 1)])
        for k in range(done + 1 - far):
            (a.run / f"{k:03}.games").unlink(missing_ok=True)
        many = min(a.steps, len(seen) // 512)
        net.train()
        lost = np.zeros(2)
        for _ in range(many):
            x, p, v = batch(seen[luck.integers(0, len(seen), 512)], luck)
            x, p, v = torch.from_numpy(x), torch.from_numpy(p), torch.from_numpy(v)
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
        line = {"round": done, "looks": looks, **json.loads(said), "choice": round(lost[0] / many, 4), "result": round(lost[1] / many, 4)}
        line |= {"window": len(seen), "played_s": round(played), "learned_s": round(time.time() - began - played)}
        with log.open("a") as f:
            f.write(json.dumps(line) + "\n")
        print(json.dumps(line), flush=True)


if __name__ == "__main__":
    main()
