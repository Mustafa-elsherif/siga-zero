// solve STONES FILE    work out every board of so many stones or fewer, exactly
//
// Fifty quiet moves end a game, so what a board is worth depends on how many have gone by. Boards at the fiftieth are
// worth what the count of stones says. From there one goes back a move at a time: what a board is worth with q quiet
// moves behind it follows from the boards it leads to with q + 1. When a step back changes no board, no further step
// will, and the work can stop. A stone taken leads to a board with fewer stones and no quiet moves, already known.
#include <atomic>
#include <cstdlib>
#include <string>
#include <thread>

#include "tables.hpp"
using namespace siga;

namespace {

using Worth = std::vector<std::int8_t>;
constexpr std::int8_t NONE = -2;

// The best that taking can lead to, for whoever is to move or to go on taking with the stone of `chain`. NONE if nothing can be taken.
int taking(const Tables& t, Bits mine, Bits theirs, int chain) {
  Board b;
  b.laid = 2 * EACH, b.mine = mine, b.theirs = theirs;
  int best = NONE;
  for (Bits s = chain >= 0 ? 1u << chain : mine; s; s &= s - 1) {
    const int i = std::countr_zero(s);
    for (Bits to = T.near[i] & b.empty(); to; to &= to - 1) {
      const int j = std::countr_zero(to);
      const Bits rest = mine & ~(1u << i), gone = b.taken(j, rest);
      if (!gone) continue;
      const Bits m = rest | 1u << j, h = theirs & ~gone;
      if (std::popcount(h) < 2) return 1;
      // Stop here: the other player moves, or is shut in and waits.
      Board o;
      o.laid = 2 * EACH, o.mine = h, o.theirs = m;
      int v = o.stuck() ? t(m, h) : -t(h, m);
      if (v < 1) v = std::max(v, taking(t, m, h, j));
      if ((best = std::max(best, v)) == 1) return 1;
    }
  }
  return best;
}

template <class F>
void share(std::uint64_t n, F&& f) {
  std::atomic<std::uint64_t> next{0};
  constexpr std::uint64_t some = 1 << 15;
  std::vector<std::thread> all;
  for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); k++)
    all.emplace_back([&] {
      for (std::uint64_t a; (a = next.fetch_add(some)) < n;) f(a, std::min(n, a + some));
    });
  for (auto& x : all) x.join();
}

// Every board with `a` stones against `b`, in order.
template <class F>
void boards(int a, int b, std::uint64_t from, std::uint64_t to, F&& f) {
  const std::uint64_t each = W.c[CELLS - a][b];
  Bits mine = 0;
  std::uint64_t last = ~0ull;
  for (std::uint64_t n = from; n < to; n++) {
    if (n / each != last) last = n / each, mine = set(static_cast<std::uint32_t>(last), a);
    f(n, mine, spread(set(static_cast<std::uint32_t>(n % each), b), mine));
  }
}

void pack(Tables& t, int a, int b, const Worth& w) {
  std::vector<std::uint8_t> bits(Tables::bytes(a, b));
  for (std::uint64_t n = 0; n < w.size(); n++) bits[n >> 2] |= static_cast<std::uint8_t>((w[n] + 1) << (n & 3) * 2);
  t.keep(a, b, std::move(bits));
}

// The boards of a against b and of b against a hang on each other, so they are worked out together.
void solve(Tables& t, int a, int b) {
  const int sides = a == b ? 1 : 2, have[2] = {a, b};
  Worth now[2], next[2], take[2];
  for (int s = 0; s < sides; s++) {
    const int m = have[s], h = have[1 - s];
    now[s].assign(many(m, h), static_cast<std::int8_t>((m > h) - (m < h)));
    next[s] = take[s] = now[s];
    share(many(m, h), [&](std::uint64_t from, std::uint64_t to) {
      boards(m, h, from, to, [&](std::uint64_t n, Bits mine, Bits theirs) { take[s][n] = static_cast<std::int8_t>(taking(t, mine, theirs, -1)); });
    });
  }
  int q = QUIET;
  bool still = false;
  while (q > 0 && !still) {
    q--;
    std::atomic<std::uint64_t> changed{0};
    for (int s = 0; s < sides; s++) {
      const int m = have[s], h = have[1 - s], o = sides - 1 - s;
      const Worth &same = now[s], &other = now[sides == 1 ? 0 : o];
      share(many(m, h), [&](std::uint64_t from, std::uint64_t to) {
        std::uint64_t c = 0;
        boards(m, h, from, to, [&](std::uint64_t n, Bits mine, Bits theirs) {
          int best = take[s][n];
          const Bits free = ALL & ~(mine | theirs);
          for (Bits x = mine; x && best < 1; x &= x - 1) {
            const int i = std::countr_zero(x);
            for (Bits y = T.near[i] & free; y && best < 1; y &= y - 1) {
              const int j = std::countr_zero(y);
              const Bits rest = mine & ~(1u << i), moved = rest | 1u << j;
              Board b;
              b.mine = mine, b.theirs = theirs;
              if (best != NONE && b.taken(j, rest)) continue;  // counted among those that take
              b.mine = theirs, b.theirs = moved;
              const int v = b.stuck() ? same[number(moved, theirs)] : -other[number(theirs, moved)];
              best = std::max(best, v);
            }
          }
          // Shut in: this can only come up as a board where the other player goes on. Nobody asks what it is worth.
          if (best == NONE) best = same[n];
          next[s][n] = static_cast<std::int8_t>(best);
          c += best != same[n];
        });
        changed += c;
      });
    }
    for (int s = 0; s < sides; s++) std::swap(now[s], next[s]);
    still = changed == 0;
  }
  for (int s = 0; s < sides; s++) {
    std::uint64_t c[3] = {};
    for (std::int8_t v : now[s]) c[v + 1]++;
    const double all = static_cast<double>(now[s].size());
    std::printf("{\"mine\": %d, \"theirs\": %d, \"boards\": %zu, \"won\": %.4f, \"even\": %.4f, \"lost\": %.4f, \"settled_after\": %d}\n", have[s], have[1 - s],
                now[s].size(), static_cast<double>(c[2]) / all, static_cast<double>(c[1]) / all, static_cast<double>(c[0]) / all, still ? QUIET - q - 1 : -1);
    std::fflush(stdout);
    pack(t, have[s], have[1 - s], now[s]);
  }
}

}  // namespace

int main(int n, char** a) {
  if (n != 3) return std::fputs("solve STONES FILE\n", stderr), 2;
  const int stones = std::atoi(a[1]);
  Tables t;
  Tables::each(stones, [&](int m, int h) {
    if (m <= h) solve(t, m, h);
  });
  std::FILE* f = std::fopen(a[2], "wb");
  if (!f) return 1;
  Tables::each(stones, [&](int m, int h) { std::fwrite(t.at(m, h).data(), 1, t.at(m, h).size(), f); });
  return std::fclose(f);
}
