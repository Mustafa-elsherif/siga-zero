# Siga · سيجة

**The game that Egyptians play in holes in the sand, and a player that learned it alone.**

[**Play it**](https://mustafa-elsherif.github.io/siga-zero/?lang=en) · [العب بالعربية](https://mustafa-elsherif.github.io/siga-zero/?lang=ar) · [README بالعربية](README.ar.md) · [How it works and how well](docs/method.md)

[![Twenty-five holes in the sand of Dakhla, with blue and buff stones laid in them in the middle of a game](docs/pictures/board.webp)](https://mustafa-elsherif.github.io/siga-zero/?lang=en)

Dig twenty-five holes, gather twelve pebbles and twelve bits of broken pot, and two people can play siga. Edward Lane wrote it down in Cairo in the 1830s, and it is still played.

This player was told the rules and nothing else. It began at random, played 31,800 games against itself on two processor cores, and learned from who won. You can play it in the browser, or play a friend on the same phone.

## How good is it?

![Hard endings kept without a mistake. Share of endings on which a wrong move gives something away. Moves by chance keep 49%.](docs/diagrams/results.webp)

| Against | Won | Even | Lost |
|---|---:|---:|---:|
| A player that looks four moves ahead | 42 | 3 | 5 |
| A player that tries 800 games by chance for each move | 43 | 4 | 3 |

It has not been tested against masters of the game. Rules differ from place to place, and it knows one set of them.

## Endings are not guessed

When seven stones or fewer are left, it is known who wins. Every such board, 64 million of them, was worked out backwards from the end:

- Four stones always beat two.
- With three against three, whoever is to move wins 15.6% of boards. Nearly all the rest are even.
- Whatever can be forced with seven stones can be forced within 19 moves.

They also make an exam that the player never studied for. On boards where a wrong move gives something away, moves by chance are right 49% of the time. Its first glance is right 91% of the time, and 98.7% when it may look ahead.

## What is in the page

- **Four levels**, from a beginner that is easily fooled to the strongest there is, or two people on one phone.
- **Show me a move**, and moves can be taken back.
- **Where the game turned.** When it is over, the page goes back to the move that cost the most.
- **Endings.** Set up a board of up to six stones and see what every move comes to.
- **How it learned**, with every number taken from [the file that the measuring wrote](docs/measured.json).

It runs in your browser, in Arabic and English. Nothing is sent anywhere.

## How it works

![How it works. Play: 600 games against itself. Think: A tree search looks ahead where the network points. Learn: From who won, and from where the search looked. Again: 53 times, 31,800 games. Exam: 64 million endings, solved exactly, that it never studied.](docs/diagrams/how-it-works.webp)

## Run it

```sh
git clone https://github.com/Mustafa-elsherif/siga-zero && cd siga-zero/web
npm ci && npm run dev
```

To work out the endings, or to teach a player of your own, you need a C++20 compiler and [uv](https://docs.astral.sh/uv/):

```sh
mkdir -p build tables && uv sync
g++ -std=c++20 -O3 -march=native core/solve.cpp -o build/solve -pthread
build/solve 7 tables/7.bin                                  # every ending of seven stones or fewer

g++ -std=c++20 -O3 -march=native -ffast-math core/play.cpp -o build/play -pthread
uv run python train/learn.py runs/mine --hours 3            # play, learn, and begin again
uv run python train/measure.py runs/mine --ages 0 10 30     # how good has it become?
```

| Folder | What is in it |
|---|---|
| `core/` | the engine in C++ with no libraries: the rules, the network, the search, the endings |
| `train/` | learning and measuring, in Python with PyTorch |
| `web/` | the page, with the same engine as WebAssembly |
| `tests/` | boards drawn by hand, ten thousand games by chance, and the engine held against PyTorch |

## The sand

The board is dug in a real photograph of the desert at Dakhla Oasis. The holes, the rims and the stones are computed, with light that comes from where the sun stood in the picture. [How](docs/method.md#the-ground).

Code under the [MIT licence](LICENSE). The photograph, Lane's drawing and the typefaces are credited in [CREDITS.md](CREDITS.md). If siga is played otherwise where you are, [please say how](https://github.com/Mustafa-elsherif/siga-zero/issues/new?template=rules.yml).
