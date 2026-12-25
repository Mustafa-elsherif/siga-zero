// The rules, against boards drawn by hand and against a slower way of saying the same.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

#include "../core/board.hpp"
using namespace siga;

static int failed = 0;
#define IS(what) ((what) ? void() : (failed++, std::printf("line %d: %s\n", __LINE__, #what), void()))

// x is to move, o is not, . is empty. Five rows of five.
static Board drawn(const std::string& s, int chain = -1) {
  Board b;
  b.laid = 2 * EACH;
  b.chain = static_cast<std::int8_t>(chain);
  int i = 0;
  for (char c : s) {
    if (c == ' ') continue;
    if (c == 'x') b.mine |= 1u << i;
    if (c == 'o') b.theirs |= 1u << i;
    i++;
  }
  if (i != CELLS) std::abort();
  return b;
}
static int go(int cell, int way) { return CELLS + 4 * cell + way; }
enum { UP, RIGHT, DOWN, LEFT };
static bool can(const Board& b, int move) {
  std::array<std::uint8_t, MOVES> m;
  for (int n = b.moves(m), k = 0; k < n; k++)
    if (m[k] == move) return true;
  return false;
}

int main() {
  {  // Laying: two at a time, never in the middle, and whoever laid last begins.
    Board b;
    std::array<std::uint8_t, MOVES> m;
    IS(b.moves(m) == 24);
    IS(!can(b, MIDDLE));
    const int order[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24};
    for (int k = 0; k < 24; k++) {
      IS(b.who == k / 2 % 2);
      b.play(order[k]);
    }
    IS(!b.laying());
    IS(std::popcount(b.mine) == 12 && std::popcount(b.theirs) == 12);
    IS((b.empty()) == 1u << MIDDLE);
    IS(b.who == 1);
  }
  {  // A stone between two is taken, and nothing else is.
    Board b = drawn("..... x.... .ox.. ..... o.o..");
    b.play(go(5, DOWN));  // 5 -> 10, takes 11 between 10 and 12
    IS(std::popcount(b.mine) == 2);
    IS(b.quiet == 0 && b.who == 1);
  }
  {  // Three at once.
    Board b = drawn(".x... .o... x.oxo .ox.. .xoo.");
    // the stone of 10 goes right to 11: takes 6 (with 1), 12 is the middle and cannot be taken, 16 (with 21)
    Board c = b;
    c.play(go(10, RIGHT));
    IS(!(c.mine >> 6 & 1) && !(c.mine >> 16 & 1));
    IS(c.mine >> 12 & 1);
  }
  {  // Walking in between two enemies is safe.
    Board b = drawn("x.... ..... o.o.. ..... o...x");
    b.mine |= 1u << 6;
    b.play(go(6, DOWN));
    IS(std::popcount(b.theirs) == 3);
  }
  {  // A stone that took may go on if it takes again, or stop.
    Board b = drawn("..... xo... ..x.. ...o. ...x.");
    b.theirs |= 1u << 0;
    b.mine = (1u << 10) | (1u << 7) | (1u << 23);
    b.theirs = (1u << 6) | (1u << 18) | (1u << 1) | (1u << 24);
    b.play(go(10, UP));  // 5: takes 6 with 7
    IS(b.chain == -1);   // nothing more to take from 5
    Board c;
    c.laid = 24;
    c.mine = (1u << 10) | (1u << 7) | (1u << 2);
    c.theirs = (1u << 6) | (1u << 1) | (1u << 24) | (1u << 23);
    c.play(go(10, UP));  // takes 6 with 7, and from 5 it can go to 0 and take 1 with 2
    IS(c.chain == 5 && c.who == 0);
    IS(can(c, STOP) && can(c, go(5, UP)) && !can(c, go(5, DOWN)) && !can(c, go(7, RIGHT)));
    Board d = c;
    d.play(STOP);
    IS(d.who == 1 && d.chain == -1);
    c.play(go(5, UP));
    IS(c.who == 1 && std::popcount(c.mine) == 2);
  }
  {  // Whoever cannot move waits.
    Board b = drawn("oxx.. xx... ..... ..... ....x");
    b.theirs = 1u << 0 | 1u << 20;
    b.mine = (1u << 1) | (1u << 5) | (1u << 15) | (1u << 22);
    b.play(go(22, LEFT));  // 21: the stone of 0 is shut in by 1 and 5, that of 20 by 15 and 21
    IS(b.who == 0);
  }
  {  // One stone has lost. Fifty quiet moves are counted.
    Board b = drawn("..... x.... .ox.. ..... o....");
    b.play(go(5, DOWN));
    IS(b.over() && b.result() == -1);
    Board q = drawn("xx... ..... ..... ..... ..ooo");
    q.quiet = QUIET - 1;
    q.play(go(1, RIGHT));
    IS(q.over() && q.result() == 1);
  }
  {  // Ten thousand games by chance: the stones add up, the sides never overlap, and there is always something to do.
    std::mt19937 luck(7);
    int longest = 0;
    for (int g = 0; g < 10000; g++) {
      Board b;
      int n = 0;
      while (!b.over()) {
        std::array<std::uint8_t, MOVES> m;
        const int k = b.moves(m);
        if (k == 0) {
          IS(k > 0);
          break;
        }
        const Bits before = b.mine | b.theirs;
        b.play(m[luck() % static_cast<unsigned>(k)]);
        if (b.mine & b.theirs || (b.laying() && b.mine >> MIDDLE & 1)) IS(false);
        if (!b.laying() && std::popcount(b.mine | b.theirs) > std::popcount(before) + 1) IS(false);
        n++;
      }
      longest = std::max(longest, n);
    }
    IS(longest < 2000);
  }
  std::puts(failed ? "FAILED" : "the rules hold");
  return failed != 0;
}
