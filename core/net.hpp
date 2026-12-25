// The network that looks at a board: a few small convolutions over twenty-five cells, written out by hand.
// It gives a share to each thing that can be done, and says who is likely to win.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "board.hpp"

namespace siga {

constexpr int PLANES = 8;

struct View {
  alignas(64) float x[CELLS][PLANES];
};

inline void look(const Board& b, View& v) {
  std::memset(v.x, 0, sizeof v.x);
  const float left = static_cast<float>(2 * EACH - b.laid) / (2 * EACH), calm = static_cast<float>(b.quiet) / QUIET;
  for (int i = 0; i < CELLS; i++) {
    float* x = v.x[i];
    x[0] = static_cast<float>(b.mine >> i & 1);
    x[1] = static_cast<float>(b.theirs >> i & 1);
    x[2] = i == MIDDLE;
    x[3] = left;
    x[4] = b.laying() && b.laid % 2 == 1;
    x[5] = b.chain == i;
    x[6] = calm;
    x[7] = 1;
  }
}

class Net {
 public:
  static constexpr int WIDE = 32, DEEP = 4, HEAD = 4, THINK = 32;

  static constexpr std::size_t size() {
    std::size_t n = 9 * PLANES * WIDE + WIDE;
    n += DEEP * 2 * (9 * WIDE * WIDE + WIDE);
    n += WIDE * 5 + 5 + WIDE + 1;                          // the policy: five things a cell can do, and to stop
    n += WIDE * HEAD + HEAD + CELLS * HEAD * THINK + THINK + THINK + 1;  // who is likely to win
    return n;
  }

  explicit Net(std::vector<float> weights) : w_(std::move(weights)) {}
  static Net read(const char* path) {
    std::vector<float> w(size());
    std::FILE* f = std::fopen(path, "rb");
    const bool good = f && std::fread(w.data(), 4, w.size(), f) == w.size();
    if (f) std::fclose(f);
    if (!good) {
      std::fprintf(stderr, "%s is not a network of %zu numbers\n", path, size());
      std::exit(1);
    }
    return Net(std::move(w));
  }

  // `policy` gets a number for each of the MOVES, before they are made into shares.
  float operator()(const Board& b, float* policy) const {
    View v;
    look(b, v);
    alignas(64) float a[CELLS][WIDE], h[CELLS][WIDE], o[CELLS][WIDE];
    const float* w = w_.data();
    w = conv<PLANES>(w, v.x, a);
    relu(a);
    for (int d = 0; d < DEEP; d++) {
      w = conv<WIDE>(w, a, h);
      relu(h);
      w = conv<WIDE>(w, h, o);
      for (int i = 0; i < CELLS; i++)
        for (int c = 0; c < WIDE; c++) a[i][c] = std::max(0.f, a[i][c] + o[i][c]);
    }
    float mean[WIDE] = {};
    for (int i = 0; i < CELLS; i++)
      for (int c = 0; c < WIDE; c++) mean[c] += a[i][c] / CELLS;
    for (int i = 0; i < CELLS; i++) {
      float five[5];
      for (int k = 0; k < 5; k++) five[k] = w[WIDE * 5 + k];
      for (int c = 0; c < WIDE; c++)
        for (int k = 0; k < 5; k++) five[k] += a[i][c] * w[c * 5 + k];
      policy[i] = five[0];
      for (int k = 0; k < 4; k++) policy[CELLS + 4 * i + k] = five[k + 1];
    }
    w += WIDE * 5 + 5;
    policy[STOP] = w[WIDE];
    for (int c = 0; c < WIDE; c++) policy[STOP] += mean[c] * w[c];
    w += WIDE + 1;
    float thin[CELLS * HEAD];
    for (int i = 0; i < CELLS; i++)
      for (int k = 0; k < HEAD; k++) {
        float s = w[WIDE * HEAD + k];
        for (int c = 0; c < WIDE; c++) s += a[i][c] * w[c * HEAD + k];
        thin[i * HEAD + k] = std::max(0.f, s);
      }
    w += WIDE * HEAD + HEAD;
    float think[THINK];
    std::memcpy(think, w + CELLS * HEAD * THINK, sizeof think);
    for (int i = 0; i < CELLS * HEAD; i++)
      for (int k = 0; k < THINK; k++) think[k] += thin[i] * w[i * THINK + k];
    w += CELLS * HEAD * THINK + THINK;
    float value = w[THINK];
    for (int k = 0; k < THINK; k++) value += std::max(0.f, think[k]) * w[k];
    return std::tanh(value);
  }

 private:
  std::vector<float> w_;

  static void relu(float (&a)[CELLS][WIDE]) {
    for (auto& row : a)
      for (float& x : row) x = std::max(0.f, x);
  }

  // Thirty-two sums at once, in as many registers as the machine needs for them.
  typedef float Lane __attribute__((vector_size(WIDE * 4), aligned(4), may_alias));
#ifdef __wasm__
  static constexpr int ABREAST = 1;
#else
  static constexpr int ABREAST = N;  // a whole row of cells together, so that no sum waits for the one before it
#endif

  // Three by three, with nothing beyond the edge.
  template <int IN>
  static const float* conv(const float* w, const float (&in)[CELLS][IN], float (&out)[CELLS][WIDE]) {
    alignas(64) float wide[N + 2][N + 2][IN] = {};
    for (int i = 0; i < CELLS; i++) std::memcpy(wide[i / N + 1][i % N + 1], in[i], sizeof in[i]);
    const float* bias = w + 9 * IN * WIDE;
    for (int i = 0; i < CELLS; i += ABREAST) {
      const auto* at = &wide[i / N][i % N];
      Lane sum[ABREAST];
      for (auto& s : sum) s = *reinterpret_cast<const Lane*>(bias);
      for (int k = 0; k < 9; k++) {
        const auto* from = at + k / 3 * (N + 2) + k % 3;
        const float* m = w + k * IN * WIDE;
        for (int f = 0; f < IN; f++) {
          const Lane& l = *reinterpret_cast<const Lane*>(m + f * WIDE);
          for (int c = 0; c < ABREAST; c++) sum[c] += l * from[c][f];
        }
      }
      for (int c = 0; c < ABREAST; c++) std::memcpy(out[i + c], &sum[c], sizeof(Lane));
    }
    return bias + WIDE;
  }
};

}  // namespace siga
