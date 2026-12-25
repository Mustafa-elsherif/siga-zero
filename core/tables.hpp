// Every board with few stones left, numbered, and what perfect play makes of it.
#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>

#include "board.hpp"

namespace siga {

// How many ways there are to choose k of n.
struct Ways {
  std::uint32_t c[CELLS + 1][CELLS + 1]{};
  constexpr Ways() {
    for (int n = 0; n <= CELLS; n++) {
      c[n][0] = 1;
      for (int k = 1; k <= n; k++) c[n][k] = c[n - 1][k - 1] + (k < n ? c[n - 1][k] : 0);
    }
  }
};
inline constexpr Ways W{};

// The number of a set of cells among all sets as large.
inline std::uint32_t number(Bits b) {
  std::uint32_t n = 0;
  for (int k = 1; b; b &= b - 1) n += W.c[std::countr_zero(b)][k++];
  return n;
}
inline Bits set(std::uint32_t n, int many) {
  Bits b = 0;
  for (int k = many, i = CELLS - 1; k > 0; i--)
    if (W.c[i][k] <= n) n -= W.c[i][k--], b |= 1u << i;
  return b;
}
// The cells of `b` counted without those of `skip`, and back.
inline Bits squeeze(Bits b, Bits skip) {
  Bits out = 0;
  for (; b; b &= b - 1) {
    const int i = std::countr_zero(b);
    out |= 1u << (i - std::popcount(skip & ((1u << i) - 1)));
  }
  return out;
}
inline Bits spread(Bits b, Bits skip) {
  for (Bits s = skip; s; s &= s - 1) {
    const Bits low = (s & -s) - 1;
    b = (b & low) | (b & ~low) << 1;
  }
  return b;
}

inline std::uint64_t many(int mine, int theirs) { return std::uint64_t{W.c[CELLS][mine]} * W.c[CELLS - mine][theirs]; }
inline std::uint64_t number(Bits mine, Bits theirs) {
  return std::uint64_t{number(mine)} * W.c[CELLS - std::popcount(mine)][std::popcount(theirs)] + number(squeeze(theirs, mine));
}

// What each board is worth to the player whose turn it is, just after a stone was taken: -1, 0 or 1. Two bits for each.
class Tables {
 public:
  static constexpr int MOST = 8;
  bool has(int a, int b) const { return a <= MOST && b <= MOST && !t_[a][b].empty(); }
  int operator()(Bits mine, Bits theirs) const {
    const int a = std::popcount(mine), b = std::popcount(theirs);
    if (a < 2 || b < 2) return (a > b) - (a < b);
    const std::uint64_t n = number(mine, theirs);
    return (t_[a][b][n >> 2] >> (n & 3) * 2 & 3) - 1;
  }
  void keep(int a, int b, std::vector<std::uint8_t> bits) { t_[a][b] = std::move(bits); }
  const std::vector<std::uint8_t>& at(int a, int b) const { return t_[a][b]; }

  // The order in which they are made and written: few stones first.
  template <class F>
  static void each(int stones, F&& f) {
    for (int n = 4; n <= stones; n++)
      for (int a = n / 2; a >= 2; a--) {
        f(a, n - a);
        if (a != n - a) f(n - a, a);
      }
  }
  static std::uint64_t bytes(int a, int b) { return (many(a, b) + 3) / 4; }

  bool read(const char* path, int stones) {
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    bool good = true;
    each(stones, [&](int a, int b) {
      std::vector<std::uint8_t> t(bytes(a, b));
      good = good && std::fread(t.data(), 1, t.size(), f) == t.size();
      if (good) keep(a, b, std::move(t));
    });
    std::fclose(f);
    return good;
  }

 private:
  std::vector<std::uint8_t> t_[MOST + 1][MOST + 1];
};

}  // namespace siga
