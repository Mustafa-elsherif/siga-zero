// The numbering goes both ways, and what the tables say agrees with looking ahead move by move, by the rules of board.hpp alone.
#include <cstdio>
#include <random>

#include "../core/tables.hpp"
using namespace siga;

static int failed = 0;
#define IS(what) ((what) ? void() : (failed++, std::printf("line %d: %s\n", __LINE__, #what), void()))

static Board board(Bits mine, Bits theirs) {
  Board b;
  b.laid = 2 * EACH, b.mine = mine, b.theirs = theirs;
  return b;
}

// Look `deep` moves ahead with play() and trust the tables beyond, for boards where no quiet move has gone by for long.
static int ahead(const Tables& t, const Board& b, int deep) {
  if (b.over()) return b.result();
  if (deep == 0 && b.chain < 0) return t(b.mine, b.theirs);
  std::array<std::uint8_t, MOVES> m;
  int best = -1;
  for (int n = b.moves(m), k = 0; k < n && best < 1; k++) {
    Board c = b;
    c.play(m[k]);
    const int v = ahead(t, c, c.chain >= 0 ? deep : std::max(0, deep - 1));
    best = std::max(best, c.who == b.who ? v : -v);
  }
  return best;
}

int main(int argc, char** argv) {
  Tables t;
  if (argc < 2 || !t.read(argv[1], 6)) return std::puts("give the table of six stones"), 1;
  std::mt19937 luck(3);
  for (int k = 0; k < 200000; k++) {
    const int a = 1 + static_cast<int>(luck() % 6), b = 1 + static_cast<int>(luck() % 6);
    const std::uint64_t n = luck() % many(a, b), each = W.c[CELLS - a][b];
    const Bits mine = set(static_cast<std::uint32_t>(n / each), a), theirs = spread(set(static_cast<std::uint32_t>(n % each), b), mine);
    IS(std::popcount(mine) == a && std::popcount(theirs) == b && !(mine & theirs));
    IS(number(mine, theirs) == n);
  }
  const int have[][2] = {{2, 2}, {2, 3}, {3, 2}, {3, 3}, {2, 4}, {4, 2}};
  for (const auto& [a, b] : have)
    for (int k = 0; k < 3000; k++) {
      const std::uint64_t n = luck() % many(a, b), each = W.c[CELLS - a][b];
      const Bits mine = set(static_cast<std::uint32_t>(n / each), a), theirs = spread(set(static_cast<std::uint32_t>(n % each), b), mine);
      const Board x = board(mine, theirs);
      if (x.stuck()) continue;
      const int says = t(mine, theirs);
      // Four moves on, the count of quiet moves is four. The tables settle long before the fiftieth, so they still hold.
      IS(ahead(t, x, 1) == says);
      IS(ahead(t, x, 4) == says);
    }
  // Turned or mirrored, a board is worth the same.
  for (int k = 0; k < 20000; k++) {
    const std::uint64_t n = luck() % many(3, 3), each = W.c[22][3];
    const Bits mine = set(static_cast<std::uint32_t>(n / each), 3), theirs = spread(set(static_cast<std::uint32_t>(n % each), 3), mine);
    const auto turn = [](Bits s) {
      Bits out = 0;
      for (int i = 0; i < CELLS; i++)
        if (s >> i & 1) out |= 1u << (i % N * N + N - 1 - i / N);
      return out;
    };
    IS(t(mine, theirs) == t(turn(mine), turn(theirs)));
  }
  std::puts(failed ? "FAILED" : "the tables hold");
  return failed != 0;
}
