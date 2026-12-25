# Taking part

Rules differ from village to village. If siga is played otherwise where you are, open an issue and say how: how the first stones are laid, who begins, what happens to a player who cannot move, and how a game ends. That is worth as much here as code.

## Setting up

You need a C++20 compiler, [uv](https://docs.astral.sh/uv/) and Node 22.18 or newer.

```sh
uv sync                                                      # Python, torch and the compiler for the browser
mkdir -p build && g++ -std=c++20 -O3 -march=native -ffast-math core/play.cpp -o build/play -pthread
cd web && npm ci && npm run dev
```

## Before a pull request

```sh
g++ -std=c++20 -O1 -g -fsanitize=address,undefined tests/test_board.cpp -o build/board && build/board
uv run ruff format --check . && uv run ruff check . && uv run mypy && uv run pytest
cd web && npm run lint && npm test && npm run build && npm run e2e
```

- The rules are written twice, in `core/board.hpp` and in `web/src/rules.ts`. A test plays 400 games through both, so a change to one needs the other.
- After a change to anything in `core/`, run `core/build-web.sh` and commit `web/public/engine.wasm`. The check compares it byte for byte.
- Whatever the page or the README claims about strength comes from `docs/measured.json`, which `train/measure.py` writes. Do not write numbers in by hand.
