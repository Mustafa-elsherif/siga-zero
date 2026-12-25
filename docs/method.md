# How it works

Three things are in this repository: the game, an exact answer for its endings, and a player that learned the rest alone. This page says how each is made, and what was chosen and why.

## The rules that are played

Siga has no single book of rules. These follow Lane (1836) where he is clear, and say so where they do not.

| Rule | Where it is from |
|---|---|
| Five by five eyes, twelve stones each, laid two at a time, the middle left empty | Lane |
| Whoever laid the last two stones moves first | a common custom. Lane does not say who begins |
| The first four stones are laid freely | our choice. In Lane's, they go in four fixed eyes |
| One step along a row or a column. An enemy between the stone that moved and another of its side is taken | Lane |
| A stone that has taken may go on if it takes again | Lane |
| A stone in the middle eye cannot be taken | a common custom. Lane does not mention it |
| Whoever cannot move waits | one of several customs. In Lane's game one asks for a way to be opened, and the other gives up a stone to open it |
| One stone left has lost, since one stone can never take | a common custom. Lane does not say how the game ends |
| After fifty moves in which nothing was taken, more stones win | our choice, so that every game ends. People agree to stop |

`core/board.hpp` holds the rules in a hundred and fifty lines: each side is twenty-five bits. `web/src/rules.ts` says them again for the page. A test plays 400 games through both and compares every board and everything that can be done from it.

## Endings: worked out, not learned

`core/solve.cpp` numbers every board on which seven stones or fewer are left, and works out what each is worth if neither side errs.

It goes backwards. After fifty quiet moves the count of stones decides, so what a board is worth depends on how many quiet moves have gone by. Boards at the fiftieth are known. A board with 49 behind it is worth the best of what it leads to at the fiftieth, one with 48 the best at the 49th, and so on. As soon as one step back changes no board at all, no further step ever will, and what is left is the answer for a game that has all fifty moves before it. That happened after 19 steps at most: **whatever can be forced with three stones against three, or four against three, can be forced within 19 moves.**

| Yours | Theirs | Boards | Won | Even | Lost |
|---:|---:|---:|---:|---:|---:|
| 2 | 2 | 75,900 | 3.9% | 95.9% | 0.2% |
| 3 | 2 | 531,300 | 99.8% | 0.2% | 0.0% |
| 2 | 3 | 531,300 | 0.0% | 5.1% | 94.9% |
| 3 | 3 | 3,542,000 | 15.6% | 83.1% | 1.3% |
| 4 | 2 | 2,656,500 | 100.0% | 0.0% | 0.0% |
| 2 | 4 | 2,656,500 | 0.0% | 0.0% | 100.0% |
| 4 | 3 | 16,824,500 | 98.8% | 1.2% | 0.0% |
| 3 | 4 | 16,824,500 | 0.7% | 16.5% | 82.8% |
| 5 | 2 | 10,094,700 | 100.0% | 0.0% | 0.0% |
| 2 | 5 | 10,094,700 | 0.0% | 0.0% | 100.0% |

Won, even and lost are for whoever is to move, over all boards, also those that no sensible game would reach.

Seven stones make 64 million boards, two bits each. The page carries those of six stones or fewer, 190 kB when packed. The tests hold the tables against looking one and four moves ahead with the rules alone, and against the same boards turned.

## The player: nothing but the rules

The idea is that of AlphaZero, cut down to what two processor cores can do in an afternoon.

**The network** (`core/net.hpp`, `train/net.py`) is small: 79,915 numbers, nine convolutions of three by three, thirty-two wide. It sees where the stones are, whose turn it is, how many are still to be laid, which stone may go on taking and how many quiet moves have gone by. It answers with a share for each thing that can be done, and with who is likely to win, from −1 to 1. It is given no count of stones, no notion of a threat and no opening.

**The search** (`core/search.hpp`) grows a tree of boards. Each look goes down the tree to where the network's shares and what has been found so far point, asks the network about one new board, and carries the answer back up. No game is played out by chance.

**Learning** (`train/learn.py`) goes round and round:

1. Play 600 games against oneself. One move in four is thought about for 160 looks, with some chance mixed into the first choice so that no two games are alike. The others get 32 looks, which finishes more games in the same time, and what is scarce is results.
2. Learn from the last twenty rounds: 500 steps of 512 boards, each turned or mirrored by chance. The shares are taught by where the search looked, and only on the moves that were thought about for long. The likely winner is taught by who won.
3. Write the network down and begin again.

Steps of learning were of size 0.02 at first, and a fifth of that for the last few rounds. There were 53 rounds, 31,800 games and three million boards, in 3.6 hours.

The engine that plays is written by hand in C++, and gets through about 17,000 boards a second on one core. A test holds it against torch on the same boards, to within a thousandth. The page runs the same C++ compiled to WebAssembly.

When few stones are left, the player on the page asks the tables instead of the network. If the board itself is in the tables, only moves that keep the best result are considered, and the search is left to find how to get there before the quiet moves run out.

## How good is it?

Networks of six ages played each other and three players that never learn, 50 games to a pair, half with each side, 100 looks for each move. Strength is an Elo rating fitted to all the results together, with random play at nought. The second number is one standard error.

| Games played against itself | Strength | Endings kept at a glance | Endings kept with 100 looks |
|---:|---:|---:|---:|
| 0 | 60 ± 47 | 51% | 64% |
| 1,200 | 708 ± 74 | 66% | 95.7% |
| 3,000 | 801 ± 75 | 76% | 97.4% |
| 7,200 | 886 ± 75 | 85% | 98% |
| 15,000 | 1,059 ± 78 | 88% | 98.6% |
| 31,800 | 1,195 ± 82 | 91% | 98.7% |

| Players that never learn | Strength | The last network against it: won, even, lost |
|---|---:|---:|
| Plays at random | 0 | 50, 0, 0 |
| Looks four moves ahead and counts stones | 745 | 42, 3, 5 |
| Tries 800 games by chance for each move | 773 | 43, 4, 3 |

**The endings** are an exam that it never studied for. Boards of four to seven stones are drawn at random, and only those are asked on which some moves give away part of what could be had. A move is right if it keeps the best that is possible. Moves by chance are right on 49% of them. At a glance means the network's first choice, with no looking ahead at all.

**What it does.** For the very first stone it first came to like the four corners, where a stone can never be caught between two others: they had 36% of its choice after 7,200 games. Later it changed its mind, and now 64% goes to the eight eyes beside the corners. In the last ten rounds of learning, whoever laid second won 64% of the games, whoever laid first 25%, and 11% were even. That is how this player plays against itself, and not a proof about siga.

## The ground

The sand behind the board is a photograph of ripples at Dakhla Oasis. Sand is nearly flat, so a picture of it can be seen from another place by a change of coordinates, and `web/ground/blend.py` does that.

The smoothed patch, the twenty-five eyes and the stones are computed. `web/ground/ground.cpp` makes a surface with bowls, rims, strokes of a hand and grains, and follows light from a low sun and from the sky until it reaches the eye, as many times as it takes for the noise to go. The sun stands where it stood in the photograph. Each stone is drawn with the shade that it throws in its eye, so that the page only has to put pictures in places.

## What was not done

- No comparison with a strong human player. None was at hand.
- No comparison with the earlier learned player of Aljaafreh and Al-Oudat (2019), who used deep reinforcement learning on the same game. Neither their program nor its weights are published, and their rules differ in parts.
- One run of learning, from one random start. Another run would come out somewhat different.
- Only five by five. The boards of seven and nine rows have other openings and many more boards.

## Sources

- E. W. Lane, *An Account of the Manners and Customs of the Modern Egyptians*, vol. 2, London 1836, p. 54. The chapter on games is also in [the edition at Project Gutenberg](https://www.gutenberg.org/files/70796/70796-h/70796-h.htm).
- H. C. Bolton, "Seegà, an Egyptian Game", *Journal of American Folklore* 3 (1890), 132–134. [doi:10.2307/534200](https://doi.org/10.2307/534200)
- A. Aljaafreh, N. Al-Oudat, "Development of a Computer Player for Seejeh (A.K.A Seega, Siga, Kharbga) Board Game with Deep Reinforcement Learning", *Procedia Computer Science* 160 (2019), 241–247. [doi:10.1016/j.procs.2019.09.463](https://doi.org/10.1016/j.procs.2019.09.463)
- D. Silver and others, "A general reinforcement learning algorithm that masters chess, shogi, and Go through self-play", *Science* 362 (2018), 1140–1144. [doi:10.1126/science.aar6404](https://doi.org/10.1126/science.aar6404)
- D. J. Wu, "Accelerating Self-Play Learning in Go" (2019), for thinking long about some moves only. [arXiv:1902.10565](https://arxiv.org/abs/1902.10565)
