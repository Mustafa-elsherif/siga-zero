// The ground that the game is played on: a patch of sand smoothed by hand, twenty-five eyes dug in it, and the stones.
//
//     ground sand OUT      the patch without stones, seen from above and in front
//     ground stone K OUT   stone K (0-3 pale pebbles, 4-7 broken pot) in the middle eye, and what it does to the light there
//
// Light goes as it does outdoors: from a low sun, from the whole of the sky, and once more from sand to sand. What comes
// out is light, three floats a pixel, for blend.py to lay over the photograph. One unit is the way from an eye to the next.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>

struct V {
  float x, y, z;
};
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V unit(V a) { return a * (1 / std::sqrt(dot(a, a))); }
static V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// The picture, and the eye that sees it. blend.py and src/place.ts say the same.
constexpr int WIDE = 2000, HIGH = 1700;
constexpr float PITCH = 0.785398f, HALF = 0.30543f, UP = 8.7f;
static const float FOCAL = HIGH / 2 / std::tan(HALF);

static std::uint32_t mix(std::uint32_t x) {
  x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b;
  return x ^ x >> 16;
}
static float at(int x, int y, int z) { return static_cast<float>(mix(static_cast<std::uint32_t>(x * 73856093 ^ y * 19349663 ^ z * 83492791))) / 4294967296.f * 2 - 1; }
static float smooth(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
static float noise(float x, float y, float z) {
  const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int i = static_cast<int>(fx), j = static_cast<int>(fy), k = static_cast<int>(fz);
  const float u = smooth(x - fx), v = smooth(y - fy), w = smooth(z - fz);
  const auto l = [](float a, float b, float t) { return a + (b - a) * t; };
  return l(l(l(at(i, j, k), at(i + 1, j, k), u), l(at(i, j + 1, k), at(i + 1, j + 1, k), u), v),
           l(l(at(i, j, k + 1), at(i + 1, j, k + 1), u), l(at(i, j + 1, k + 1), at(i + 1, j + 1, k + 1), u), v), w);
}
static float many(float x, float y, float z, int octaves) {
  float s = 0, a = 1;
  for (int o = 0; o < octaves; o++, a *= 0.5f, x *= 2.03f, y *= 2.03f, z *= 2.03f) s += a * noise(x, y, z + 17.f * static_cast<float>(o));
  return s;
}

// The height of the sand, worked out once on a fine grid.
constexpr float REACH = 5;
constexpr int GRID = 3600;
static std::vector<float> height(GRID * GRID);
static float top = 0;

// How far a place is within the smoothed patch: above nought inside.
static float inside(float x, float y) {
  const float r = std::pow(std::pow(std::abs(x), 3.2f) + std::pow(std::abs(y), 3.2f), 1 / 3.2f);
  return 3.45f + 0.28f * many(x * 0.55f, y * 0.55f, 3, 2) + 0.05f * many(x * 3, y * 3, 8, 2) - r;
}

static float dug(float x, float y) {
  // Swept with the side of the hand: long low strokes that bend, and what the hand pushed to the edge.
  const float bend = y + 0.12f * x * x + 0.5f * many(x * 0.3f, y * 0.3f, 1, 2);
  float z = 0.012f * many(x * 0.7f, bend * 0.7f, 2, 2) + 0.0035f * many(x * 0.8f, bend * 9, 5, 3);
  const float in = inside(x, y);
  z += 0.05f * std::exp(-(in - 0.05f) * (in - 0.05f) / 0.022f) * (1 + 0.6f * many(x * 2.2f, y * 2.2f, 6, 3));
  for (int r = -2; r <= 2; r++)
    for (int c = -2; c <= 2; c++) {
      const float cx = static_cast<float>(c) + 0.035f * at(r, c, 91), cy = static_cast<float>(r) + 0.035f * at(r, c, 92);
      const float dx = x - cx, dy = y - cy;
      if (dx * dx + dy * dy > 0.5f) continue;
      const float turn = std::atan2(dy, dx), out = 0.335f + 0.012f * at(r, c, 93) + 0.018f * noise(std::cos(turn) * 1.7f, std::sin(turn) * 1.7f, static_cast<float>(r * 7 + c)) + 0.007f * noise(std::cos(turn) * 6, std::sin(turn) * 6, static_cast<float>(r * 9 + c));
      const float d = std::sqrt(dx * dx + dy * dy) / out;
      // A bowl as deep as sand will stand, and around it what came out.
      const float deep = 0.155f;
      if (d < 1) z -= deep * (1 - d * d) * (1 + 0.15f * (1 - d));
      z += 0.034f * std::exp(-(d - 1.1f) * (d - 1.1f) / 0.026f) * (1 + 0.55f * noise(std::cos(turn) * 2.2f + 9, std::sin(turn) * 2.2f, static_cast<float>(r * 5 + c)));
    }
  // The grain itself, and some coarser grains.
  z += 0.0021f * noise(x * 95, y * 95, 1) + 0.0016f * noise(x * 60, y * 60, 2) + 0.0012f * many(x * 14, y * 14, 4, 3);
  const float big = noise(x * 42, y * 42, 7);
  if (big > 0.62f) z += 0.012f * (big - 0.62f);
  return z;
}
static float ground(float x, float y) {
  const float u = (x + REACH) / (2 * REACH) * (GRID - 1), v = (y + REACH) / (2 * REACH) * (GRID - 1);
  if (u < 0 || v < 0 || u >= GRID - 1 || v >= GRID - 1) return 0;
  const int i = static_cast<int>(u), j = static_cast<int>(v);
  const float a = u - static_cast<float>(i), b = v - static_cast<float>(j);
  const float* h = &height[static_cast<std::size_t>(j) * GRID + static_cast<std::size_t>(i)];
  return (h[0] * (1 - a) + h[1] * a) * (1 - b) + (h[GRID] * (1 - a) + h[GRID + 1] * a) * b;
}

// The stones.
static int which = -1;
static V flat[14];
static float off[14];
static int faces = 0;
static V rest{0.01f, 0.0f, -0.02f};
static void cut(int k) {
  std::mt19937 luck(static_cast<unsigned>(100 + k));
  std::uniform_real_distribution<float> u(0, 1);
  if (k < 4) return;
  // A piece of a pot: two faces almost level, and five or six broken edges.
  faces = 0;
  const float lean = 0.10f + 0.10f * u(luck), way = 6.283f * u(luck);
  const V n = unit({std::sin(lean) * std::cos(way), std::sin(lean) * std::sin(way), 1});
  flat[faces] = n, off[faces++] = 0.085f + 0.02f * u(luck);
  flat[faces] = n * -1.f, off[faces++] = 0.08f;
  const int sides = 5 + k % 2;
  for (int s = 0; s < sides; s++) {
    const float t = 6.283f * (static_cast<float>(s) + 0.42f * (u(luck) - 0.5f)) / static_cast<float>(sides) + way;
    flat[faces] = unit({std::cos(t), std::sin(t), 0.35f * (u(luck) - 0.35f)}), off[faces++] = 0.19f + 0.04f * u(luck);
  }
}
static float stone(V p) {
  p = p - rest;
  const float far = std::sqrt(dot(p, p));
  if (far > 0.42f) return far - 0.36f;
  const float s = static_cast<float>(which) * 3.7f;
  if (which < 4) {
    const float t = s;
    const V q{std::cos(t) * p.x + std::sin(t) * p.y, -std::sin(t) * p.x + std::cos(t) * p.y, p.z};
    const V r{0.262f + 0.012f * at(which, 1, 1), 0.218f + 0.015f * at(which, 2, 1), 0.158f + 0.012f * at(which, 3, 1)};
    const V k{q.x / r.x, q.y / r.y, q.z / r.z};
    const float d = (std::sqrt(dot(k, k)) - 1) * r.z;
    return d + 0.026f * noise(p.x * 5 + s, p.y * 5, p.z * 5) + 0.0035f * many(p.x * 16 + s, p.y * 16, p.z * 16, 4) + 0.012f * std::max(0.f, noise(p.x * 30, p.y * 30 + s, p.z * 30) - 0.55f);
  }
  // The planes that cut it, met softly.
  float m = -1;
  float sum = 0;
  for (int f = 0; f < faces; f++) {
    // A pot is round, so its pieces are a little hollow below and swollen above.
    const float round = f == 0 ? 0.35f * (p.x * p.x + p.y * p.y) : f == 1 ? -0.25f * (p.x * p.x + p.y * p.y) : 0;
    sum += std::exp(70 * (dot(p, flat[f]) - off[f] + round));
  }
  m = std::log(sum) / 70;
  return m + 0.007f * many(p.x * 13 + s, p.y * 13, p.z * 13, 3) + 0.0025f * noise(p.x * 60, p.y * 60 + s, p.z * 60);
}

struct Hit {
  float t;
  bool rock;
};
// Where a ray meets the sand or the stone, or t < 0.
static Hit cast(V o, V d, float from, float to) {
  float t = from;
  const float roof = which < 0 ? top : 0.5f;
  if (d.z < 0 && o.z + d.z * t > roof) t = std::max(t, (roof - o.z) / d.z);
  const float run = std::sqrt(d.x * d.x + d.y * d.y);
  for (int k = 0; k < 900 && t < to; k++) {
    const V p = o + d * t;
    if (d.z >= 0 && p.z > top && which < 0) return {-1, false};
    if (std::abs(p.x) > REACH || std::abs(p.y) > REACH) return {-1, false};
    const float gap = p.z - ground(p.x, p.y);
    const float rock = which >= 0 ? stone(p) * 0.75f : 1;
    if (gap < 0.0003f || rock < 0.0003f) return {t, rock < gap};
    // The sand is nowhere steeper than about one and a half.
    t += std::max(0.0008f, std::min(rock, gap / (1.5f * run - d.z + 0.15f)));
    if (d.z > 0 && p.z > 0.45f) return {-1, false};
  }
  return {-1, false};
}

static V upright(V p, bool rock) {
  const float e = rock ? 0.0025f : 0.0016f;
  if (rock) {
    const float a = stone(p);
    return unit({stone(p + V{e, 0, 0}) - a, stone(p + V{0, e, 0}) - a, stone(p + V{0, 0, e}) - a});
  }
  return unit({ground(p.x - e, p.y) - ground(p.x + e, p.y), ground(p.x, p.y - e) - ground(p.x, p.y + e), 2 * e});
}

// Of light that falls, how much of each colour goes on.
static V colour(V p, bool rock) {
  if (!rock) return V{0.62f, 0.42f, 0.215f} * (1 + 0.16f * noise(p.x * 110, p.y * 110, 3) + 0.05f * many(p.x * 4, p.y * 4, 9, 2));
  const V q = p - rest;
  const float s = static_cast<float>(which) * 5.1f;
  if (which < 4) return V{0.86f, 0.80f, 0.70f} * (0.93f + 0.09f * many(q.x * 9 + s, q.y * 9, q.z * 9, 3) - 0.22f * std::max(0.f, noise(q.x * 26, q.y * 26 + s, q.z * 26) - 0.5f));
  const float spots = std::max(0.f, noise(q.x * 55, q.y * 55 + s, q.z * 55) - 0.55f);
  return V{0.44f, 0.105f, 0.05f} * (0.95f + 0.22f * many(q.x * 6 + s, q.y * 6, q.z * 6, 3)) + V{0.5f, 0.4f, 0.28f} * spots;
}

// From the right and from beyond, as in the photograph.
static const V SUN = unit({0.83f, 0.42f, 0.50f});
constexpr V SUNLIGHT{3.05f, 2.75f, 2.3f};
constexpr V SKY{0.062f, 0.064f, 0.070f};

struct Luck {
  std::uint32_t s;
  float operator()() { return static_cast<float>((s = mix(s + 0x9e3779b9u)) >> 8) / 16777216.f; }
};

static V light(V o, V d, float from, Luck& luck, bool& rock, bool& met) {
  V all{0, 0, 0}, left{1, 1, 1};
  for (int bounce = 0; bounce < 3; bounce++) {
    const Hit h = cast(o, d, bounce ? 0.002f : from, 100);
    if (bounce == 0) met = h.t >= 0, rock = h.rock;
    if (h.t < 0) return bounce ? all + left * SKY : all;
    const V p = o + d * h.t, n = upright(p, h.rock), a = colour(p, h.rock);
    left = left * a;
    const V up = p + n * 0.0022f;
    const float x = luck() - 0.5f, y = luck() - 0.5f;
    const V s = unit(SUN + V{x, y, x - y} * 0.022f);
    const float facing = dot(n, s);
    if (facing > 0 && cast(up, s, 0.001f, 100).t < 0) all = all + left * SUNLIGHT * (facing / 1.0f * 0.3183f);
    // On, in a way by chance.
    const float r = std::sqrt(luck()), t = 6.2831853f * luck();
    const V side = unit(std::abs(n.z) < 0.9f ? cross(n, {0, 0, 1}) : cross(n, {1, 0, 0})), other = cross(n, side);
    d = unit(side * (r * std::cos(t)) + other * (r * std::sin(t)) + n * std::sqrt(std::max(0.f, 1 - r * r)));
    o = up;
  }
  return all;
}

int main(int argc, char** argv) {
  const std::string what = argc > 1 ? argv[1] : "";
  if (!((what == "sand" && argc >= 3) || (what == "stone" && argc >= 4))) return std::fputs("ground sand OUT [LOOKS] | ground stone K OUT [LOOKS]\n", stderr), 2;
  const bool alone = what == "sand";
  const char* out = argv[alone ? 2 : 3];
  const int looks = argc > (alone ? 3 : 4) ? std::atoi(argv[alone ? 3 : 4]) : 64;
  const auto split = [](int n, auto&& f) {
    std::atomic<int> next{0};
    std::vector<std::thread> t;
    for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); k++)
      t.emplace_back([&] {
        for (int i; (i = next++) < n;) f(i);
      });
    for (auto& x : t) x.join();
  };
  split(GRID, [&](int j) {
    for (int i = 0; i < GRID; i++) {
      const auto to = [](int k) { return static_cast<float>(k) / (GRID - 1) * 2 * REACH - REACH; };
      height[static_cast<std::size_t>(j) * GRID + static_cast<std::size_t>(i)] = dug(to(i), to(j));
    }
  });
  top = *std::max_element(height.begin(), height.end()) + 0.001f;
  // The whole picture for the sand; the middle of it, twice as fine, for a stone.
  int x0 = 0, y0 = 0, w = WIDE, h = HIGH;
  float fine = 1;
  if (!alone) {
    which = std::atoi(argv[2]), cut(which);
    x0 = WIDE / 2 - 160, y0 = HIGH / 2 - 160, w = h = 640, fine = 2;
    // Let it sink until it lies on the sand.
    rest.z = 0.4f;
    for (; rest.z > -0.3f; rest.z -= 0.002f) {
      bool lies = false;
      for (int j = -40; j <= 40 && !lies; j++)
        for (int i = -40; i <= 40 && !lies; i++) {
          const float x = static_cast<float>(i) * 0.008f, y = static_cast<float>(j) * 0.008f;
          lies = stone({x, y, ground(x, y)}) < -0.012f;
        }
      if (lies) break;
    }
  }
  const V eye{0, -UP, UP}, on = unit({0, std::cos(PITCH), -std::sin(PITCH)}), right{1, 0, 0}, above = cross(right, on);
  const int passes = alone ? 1 : 2;
  std::FILE* f = std::fopen(out, "wb");
  if (!f) return 1;
  for (int pass = 0; pass < passes; pass++) {
    // For a stone: first with it, then the same place without, to know what it changes.
    const int keep = which;
    if (pass) which = -1;
    std::vector<float> all(static_cast<std::size_t>(w * h) * 4);
    split(h, [&](int y) {
      for (int x = 0; x < w; x++) {
        V sum{0, 0, 0};
        int rocks = 0;
        const auto place = [&](float a, float b) {
          const float px = static_cast<float>(x0) + (static_cast<float>(x) + a) / fine - WIDE / 2.f, py = HIGH / 2.f - static_cast<float>(y0) - (static_cast<float>(y) + b) / fine;
          return unit(on + right * (px / FOCAL) + above * (py / FOCAL));
        };
        const V mid = place(0.5f, 0.5f);
        const V g = eye + mid * (-eye.z / mid.z);
        Luck luck{mix(static_cast<std::uint32_t>(y * w + x) * 2654435761u + static_cast<std::uint32_t>(pass))};
        if (std::abs(g.x) < REACH - 0.3f && std::abs(g.y) < REACH - 0.3f && inside(g.x, g.y) > -0.9f)
          for (int k = 0; k < looks; k++) {
            bool rock = false, met = false;
            V c = light(eye, place(luck(), luck()), 0, luck, rock, met);
            const float most = std::max(c.x, std::max(c.y, c.z));
            if (most > 4) c = c * (4 / most);
            sum = sum + c;
            rocks += rock;
          }
        float* q = &all[static_cast<std::size_t>(y * w + x) * 4];
        q[0] = sum.x / static_cast<float>(looks), q[1] = sum.y / static_cast<float>(looks), q[2] = sum.z / static_cast<float>(looks), q[3] = static_cast<float>(rocks) / static_cast<float>(looks);
      }
    });
    which = keep;
    std::fwrite(all.data(), 4, all.size(), f);
  }
  return std::fclose(f);
}
