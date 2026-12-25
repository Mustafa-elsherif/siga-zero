// The rules of siga on a board of five by five, on two sets of twenty-five bits.
//
// Each player has twelve stones. They are laid two at a time, and the middle is left empty. Whoever laid the last two
// moves first. A stone moves one step along a row or a column. An enemy between the stone that moved and another of its
// side, in a line, is taken. A stone that has taken may move again if that takes again. A stone in the middle cannot be
// taken. Whoever cannot move waits. Whoever has one stone left has lost, since one stone can never take.
#pragma once
#include <array>
#include <bit>
#include <cstdint>

namespace siga {

using Bits = std::uint32_t;
constexpr int N = 5, CELLS = 25, MIDDLE = 12, EACH = 12;
constexpr int QUIET = 50;  // so many moves with nothing taken end the game, and more stones win
constexpr Bits ALL = (1u << CELLS) - 1;

// What can be done: lay a stone on a cell (0-24), move the stone of a cell one step (25 + 4 * cell + way), or stop
// after taking (125).
constexpr int MOVES = 126, STOP = 125;
constexpr std::array<int, 4> ROW{-1, 0, 1, 0}, COL{0, 1, 0, -1};
constexpr int step(int cell, int way, int far = 1) {
  const int r = cell / N + ROW[way] * far, c = cell % N + COL[way] * far;
  return r < 0 || r >= N || c < 0 || c >= N ? -1 : r * N + c;
}

struct Tables {
  std::array<std::array<std::int8_t, 4>, CELLS> one{}, two{};
  std::array<Bits, CELLS> near{};
  constexpr Tables() {
    for (int i = 0; i < CELLS; i++)
      for (int w = 0; w < 4; w++) {
        one[i][w] = static_cast<std::int8_t>(step(i, w));
        two[i][w] = static_cast<std::int8_t>(step(i, w, 2));
        if (one[i][w] >= 0) near[i] |= 1u << one[i][w];
      }
  }
};
inline constexpr Tables T{};

struct Board {
  Bits mine = 0, theirs = 0;  // of the player whose turn it is
  std::int8_t laid = 0;       // stones laid so far, by both
  std::int8_t chain = -1;     // the stone that has just taken and may take again
  std::int8_t quiet = 0;      // moves since a stone was last taken
  std::int8_t who = 0;        // whose turn it is: 0 laid the first two

  bool operator==(const Board&) const = default;
  bool laying() const { return laid < 2 * EACH; }
  Bits empty() const { return ALL & ~(mine | theirs); }

  // The stones that the stone arriving at `cell` would take.
  Bits taken(int cell, Bits friends) const {
    Bits out = 0;
    for (int w = 0; w < 4; w++) {
      const int a = T.one[cell][w], b = T.two[cell][w];
      if (b >= 0 && a != MIDDLE && (theirs >> a & 1) && (friends >> b & 1)) out |= 1u << a;
    }
    return out;
  }

  // Everything that can be done now. Never empty while the game goes on: whoever cannot move has been passed over.
  int moves(std::array<std::uint8_t, MOVES>& out) const {
    int n = 0;
    const Bits free = empty();
    if (laying()) {
      for (Bits b = free & ~(1u << MIDDLE); b; b &= b - 1) out[n++] = static_cast<std::uint8_t>(std::countr_zero(b));
      return n;
    }
    for (Bits b = chain >= 0 ? 1u << chain : mine; b; b &= b - 1) {
      const int i = std::countr_zero(b);
      for (int w = 0; w < 4; w++) {
        const int j = T.one[i][w];
        if (j < 0 || !(free >> j & 1)) continue;
        if (chain >= 0 && !taken(j, mine & ~(1u << i))) continue;
        out[n++] = static_cast<std::uint8_t>(CELLS + 4 * i + w);
      }
    }
    if (chain >= 0) out[n++] = STOP;
    return n;
  }

  bool stuck() const {
    for (Bits b = mine; b; b &= b - 1)
      if (T.near[std::countr_zero(b)] & empty()) return false;
    return true;
  }

  void turn() {
    const Bits t = mine;
    mine = theirs;
    theirs = t;
    who ^= 1;
    chain = -1;
  }

  void play(int move) {
    if (move < CELLS) {
      mine |= 1u << move;
      laid++;
      // Two stones each time. After the last two the same player begins to move.
      if (laid % 2 == 0 && laid < 2 * EACH) turn();
      if (laid == 2 * EACH && stuck()) turn();
      return;
    }
    if (move == STOP) {
      turn();
      if (stuck()) turn();
      return;
    }
    const int from = (move - CELLS) / 4, to = T.one[from][(move - CELLS) % 4];
    mine = (mine & ~(1u << from)) | 1u << to;
    const Bits gone = taken(to, mine & ~(1u << to));
    theirs &= ~gone;
    quiet = gone ? 0 : quiet + 1;
    if (gone && !over()) {
      chain = static_cast<std::int8_t>(to);
      for (int w = 0; w < 4; w++) {
        const int j = T.one[to][w];
        if (j >= 0 && (empty() >> j & 1) && taken(j, mine & ~(1u << to))) return;
      }
    }
    turn();
    if (!over() && stuck()) turn();
  }

  bool over() const {
    return !laying() && (std::popcount(mine) < 2 || std::popcount(theirs) < 2 || quiet >= QUIET);
  }
  // 1 when the player whose turn it is has won, -1 when lost, 0 when even.
  int result() const {
    const int a = std::popcount(mine), b = std::popcount(theirs);
    return (a > b) - (a < b);
  }
};

}  // namespace siga
