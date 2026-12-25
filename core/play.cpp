// play self NET GAMES LOOKS SEED FILE    games against oneself, written down for learning
// play match A B GAMES LOOKS SEED        A against B, each opening played from both sides
//                                        with `:ends` after a network, it also knows the endings of tables/6.bin
// play judge NET BOARDS OUT               what the network says of each board
// play exam NET TABLES STONES LOOKS MANY how often it keeps what the tables say can be had
// play speed NET                         how many boards a second
//
// A and B are networks, or one of the players that learned nothing: `chance`, `greedyD` (looks D moves ahead and counts
// stones), `rolloutN` (search with N games played out by chance).
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "search.hpp"
using namespace siga;

namespace {

int pick(const std::vector<Choice>& all, float heat, std::mt19937_64& luck) {
  if (heat <= 0 || all.size() < 2) return all.front().move;
  std::vector<double> w;
  for (const Choice& c : all) w.push_back(std::pow(static_cast<double>(c.visits), 1 / heat));
  return all[std::discrete_distribution<std::size_t>(w.begin(), w.end())(luck)].move;
}

// What is written down of each board: a hundred and forty bytes, read as they are by train/learn.py.
struct Seen {
  std::uint32_t mine, theirs;
  std::int8_t laid, chain, quiet, result;  // the result is for the player whose turn it was
  std::uint8_t share[MOVES] = {};          // how often each thing was looked at, 255 for the most; all nought when not to be learned from
  std::uint8_t who, none = 0;
};
static_assert(sizeof(Seen) == 140);

// One game against oneself. A quarter of the moves are thought about for long, and only those teach where to look:
// quick moves finish more games, and what is scarce is results.
std::vector<Seen> game(const Net& net, int looks, std::uint64_t seed, Board& last) {
  Search s(net, seed);
  s.set(Board{});
  std::vector<Seen> out;
  auto& luck = s.luck();
  for (int turn = 0; !s.board().over(); turn++) {
    const bool slow = luck() % 4 == 0;
    s.think(slow ? looks : looks / 5, slow);
    const auto all = s.choices();
    const Board& b = s.board();
    Seen x{b.mine, b.theirs, b.laid, b.chain, b.quiet, 0, {}, static_cast<std::uint8_t>(b.who)};
    if (slow)
      for (const Choice& c : all) x.share[c.move] = static_cast<std::uint8_t>(std::lround(255. * c.visits / all.front().visits));
    out.push_back(x);
    s.follow(pick(all, turn < 30 ? 1.f : 0.35f, luck));
  }
  last = s.board();
  return out;
}

template <class F>
void share(int many, F&& f) {
  std::atomic<int> next{0};
  std::vector<std::thread> all;
  const char* asked = std::getenv("THREADS");
  for (int k = 0, n = asked ? std::atoi(asked) : static_cast<int>(std::thread::hardware_concurrency()); k < std::max(1, n); k++)
    all.emplace_back([&] {
      for (int g; (g = next++) < many;) f(g);
    });
  for (auto& t : all) t.join();
}

int self(char** a) {
  const Net net = Net::read(a[0]);
  const int games = std::atoi(a[1]), looks = std::atoi(a[2]);
  const std::uint64_t seed = std::strtoull(a[3], nullptr, 10);
  std::FILE* f = std::fopen(a[4], "wb");
  if (!f) return 1;
  std::mutex one;
  long boards = 0, moves = 0, won[3] = {}, whole = 0;
  share(games, [&](int g) {
    Board last;
    auto seen = game(net, looks, seed + static_cast<std::uint64_t>(g), last);
    const int first = last.who == 0 ? last.result() : -last.result();
    std::lock_guard lock(one);
    moves += static_cast<long>(seen.size());
    won[first + 1]++;
    whole += last.quiet < QUIET;
    for (Seen& s : seen) s.result = static_cast<std::int8_t>(s.who == 0 ? first : -first);
    boards += static_cast<long>(seen.size());
    std::fwrite(seen.data(), sizeof(Seen), seen.size(), f);
  });
  std::fclose(f);
  std::printf("{\"games\": %d, \"boards\": %ld, \"length\": %.1f, \"first\": %.3f, \"even\": %.3f, \"second\": %.3f, \"to_the_end\": %.3f}\n", games, boards,
              static_cast<double>(moves) / games, static_cast<double>(won[2]) / games, static_cast<double>(won[1]) / games, static_cast<double>(won[0]) / games,
              static_cast<double>(whole) / games);
  return 0;
}

struct Player {
  virtual ~Player() = default;
  virtual int move(const Board& b) = 0;
};

struct Chance : Player {
  std::mt19937_64 luck;
  explicit Chance(std::uint64_t s) : luck(s) {}
  int move(const Board& b) override {
    std::array<std::uint8_t, MOVES> m;
    const int n = b.moves(m);
    return m[luck() % static_cast<unsigned>(n)];
  }
};

// Looks some moves ahead and counts stones. While stones are being laid it lays them by chance.
struct Greedy : Player {
  int deep;
  std::mt19937_64 luck;
  Greedy(int d, std::uint64_t s) : deep(d), luck(s) {}
  static int count(const Board& b) { return 10 * (std::popcount(b.mine) - std::popcount(b.theirs)); }
  static int worth(const Board& b, int left, int low, int high) {
    if (b.over()) return b.result() * (1000 + left);
    if (left == 0 && b.chain < 0) return count(b);
    std::array<std::uint8_t, MOVES> m;
    const int n = b.moves(m);
    int best = -100000;
    for (int k = 0; k < n && low < high; k++) {
      Board c = b;
      c.play(m[k]);
      const int rest = c.chain >= 0 ? left : std::max(0, left - 1);
      const int v = c.who == b.who ? worth(c, rest, low, high) : -worth(c, rest, -high, -low);
      best = std::max(best, v);
      low = std::max(low, v);
    }
    return best;
  }
  int move(const Board& b) override {
    std::array<std::uint8_t, MOVES> m;
    const int n = b.moves(m);
    if (b.laying()) return m[luck() % static_cast<unsigned>(n)];
    int best = -100001, pick = m[0], ties = 0;
    for (int k = 0; k < n; k++) {
      Board c = b;
      c.play(m[k]);
      const int v = c.who == b.who ? worth(c, deep - 1, -100000, 100000) : -worth(c, deep - 1, -100000, 100000);
      if (v > best) best = v, pick = m[k], ties = 1;
      else if (v == best && luck() % static_cast<unsigned>(++ties) == 0) pick = m[k];
    }
    return pick;
  }
};

// The same tree without a network: each new board is judged by one game played out by chance.
struct Rollout : Player {
  struct Node {
    Board b;
    std::vector<std::pair<int, int>> next;  // a move, and where it leads (-1 until tried)
    int seen = 0;
    float sum = 0;  // for the player whose turn it was before
    bool open = false;
  };
  int looks;
  std::mt19937_64 luck;
  Rollout(int n, std::uint64_t s) : looks(n), luck(s) {}
  int move(const Board& start) override {
    std::vector<Node> t;
    t.push_back({start, {}, 0, 0, false});
    for (int k = 0; k < looks; k++) {
      std::vector<int> path{0};
      while (true) {
        const int n = path.back();
        if (t[n].b.over()) break;
        if (!t[n].open) {
          std::array<std::uint8_t, MOVES> m;
          for (int c = t[n].b.moves(m), q = 0; q < c; q++) t[n].next.emplace_back(m[q], -1);
          std::shuffle(t[n].next.begin(), t[n].next.end(), luck);
          t[n].open = true;
        }
        int best = -1;
        double most = -1;
        for (int q = 0; q < static_cast<int>(t[n].next.size()); q++) {
          const int to = t[n].next[q].second;
          const double u = to < 0 ? 1e9 : 0.5 + 0.5 * t[to].sum / t[to].seen + 0.7 * std::sqrt(std::log(t[n].seen + 1.0) / t[to].seen);
          if (u > most) most = u, best = q;
          if (to < 0) break;
        }
        int& to = t[n].next[best].second;
        const bool fresh = to < 0;
        if (fresh) {
          Board b = t[n].b;
          b.play(t[n].next[best].first);
          to = static_cast<int>(t.size());
          path.push_back(to);
          t.push_back({b, {}, 0, 0, false});
          break;
        }
        path.push_back(to);
      }
      Board b = t[path.back()].b;
      while (!b.over()) {
        std::array<std::uint8_t, MOVES> m;
        const int n = b.moves(m);
        b.play(m[luck() % static_cast<unsigned>(n)]);
      }
      const int zero = b.who == 0 ? b.result() : -b.result();
      for (std::size_t q = 0; q < path.size(); q++) {
        Node& n = t[path[q]];
        n.seen++;
        if (q) n.sum += static_cast<float>(t[path[q - 1]].b.who == 0 ? zero : -zero);
      }
    }
    int best = t[0].next[0].first, most = -1;
    for (const auto& [m, to] : t[0].next)
      if (to >= 0 && t[to].seen > most) most = t[to].seen, best = m;
    return best;
  }
};

struct Learned : Player {
  Search s;
  int looks;
  Learned(const Net& n, int l, std::uint64_t seed, const Tables* t) : s(n, seed), looks(l) {
    if (t) s.trust(t, 6, QUIET - 20);
  }
  int move(const Board& b) override {
    s.set(b);
    s.think(looks);
    return s.choices().front().move;
  }
};

std::unique_ptr<Player> seat(const std::string& who, const Net* net, int looks, std::uint64_t seed, const Tables* t) {
  if (who == "chance") return std::make_unique<Chance>(seed);
  if (who.starts_with("greedy")) return std::make_unique<Greedy>(std::atoi(who.c_str() + 6), seed);
  if (who.starts_with("rollout")) return std::make_unique<Rollout>(std::atoi(who.c_str() + 7), seed);
  return std::make_unique<Learned>(*net, looks, seed, t);
}
bool plain(const std::string& who) { return who == "chance" || who.starts_with("greedy") || who.starts_with("rollout"); }

int match(char** a) {
  const std::string A = a[0], B = a[1];
  const int games = std::atoi(a[2]), looks = std::atoi(a[3]);
  const std::uint64_t seed = std::strtoull(a[4], nullptr, 10);
  Tables tables;
  std::unique_ptr<Net> nets[2];
  const Tables* ends[2] = {};
  for (int k = 0; k < 2; k++) {
    const std::string& who = k ? B : A;
    if (plain(who)) continue;
    const bool knows = who.ends_with(":ends");
    if (knows && !tables.has(2, 2) && !tables.read("tables/6.bin", 6)) return std::fputs("tables/6.bin is not there\n", stderr), 1;
    ends[k] = knows ? &tables : nullptr;
    nets[k] = std::make_unique<Net>(Net::read(who.substr(0, who.size() - (knows ? 5 : 0)).c_str()));
  }
  std::mutex one;
  int won = 0, even = 0, lost = 0;
  share(games, [&](int g) {
    // The first four stones are laid by chance, and the same four for the next game with the seats changed.
    std::mt19937_64 luck(seed * 1000003 + static_cast<std::uint64_t>(g / 2));
    Board b;
    for (int k = 0; k < 4; k++) {
      std::array<std::uint8_t, MOVES> m;
      const int n = b.moves(m);
      b.play(m[luck() % static_cast<unsigned>(n)]);
    }
    auto pa = seat(A, nets[0].get(), looks, luck(), ends[0]), pb = seat(B, nets[1].get(), looks, luck(), ends[1]);
    const int side = g % 2;
    while (!b.over()) b.play((b.who == side ? pa : pb)->move(b));
    const int r = b.who == side ? b.result() : -b.result();
    std::lock_guard lock(one);
    (r > 0 ? won : r < 0 ? lost : even)++;
  });
  std::printf("{\"a\": \"%s\", \"b\": \"%s\", \"looks\": %d, \"won\": %d, \"even\": %d, \"lost\": %d}\n", A.c_str(), B.c_str(), looks, won, even, lost);
  return 0;
}

// What the network says of boards written by `self`, for the tests to hold against torch.
int judge(char** a) {
  const Net net = Net::read(a[0]);
  std::FILE *in = std::fopen(a[1], "rb"), *out = std::fopen(a[2], "wb");
  if (!in || !out) return 1;
  for (Seen s; std::fread(&s, sizeof s, 1, in) == 1;) {
    Board b;
    b.mine = s.mine, b.theirs = s.theirs, b.laid = s.laid, b.chain = s.chain, b.quiet = s.quiet;
    float p[MOVES + 1];
    p[MOVES] = net(b, p);
    std::fwrite(p, 4, MOVES + 1, out);
  }
  std::fclose(in), std::fclose(out);
  return 0;
}

// How a network does against the truth: boards of few stones by chance, where what is done can matter. Of what perfect play
// would still have, how often is it kept? With LOOKS 1 the network answers at a glance.
int exam(char** a) {
  const Net net = Net::read(a[0]);
  Tables t;
  const int stones = std::atoi(a[2]), looks = std::atoi(a[3]), many = std::atoi(a[4]);
  if (!t.read(a[1], stones)) return 1;
  std::mutex one;
  int asked[Tables::MOST + 1] = {}, kept[Tables::MOST + 1] = {}, guess[Tables::MOST + 1] = {};
  share(many, [&](int g) {
    std::mt19937_64 luck(static_cast<std::uint64_t>(g) + 77);
    while (true) {
      const int all = 4 + g % (stones - 3), mine = 2 + static_cast<int>(luck() % static_cast<unsigned>(all - 3));
      Board b;
      b.laid = 2 * EACH;
      while (std::popcount(b.mine) < mine) b.mine |= 1u << luck() % CELLS;
      while (std::popcount(b.theirs) < all - mine) b.theirs |= 1u << luck() % CELLS & ~b.mine;
      if (b.stuck()) continue;
      Search s(net);
      s.trust(&t, 0, 0);
      std::array<std::uint8_t, MOVES> m;
      const int n = b.moves(m);
      int low = 1, high = -1;
      for (int k = 0; k < n; k++) low = std::min(low, s.promised(b, m[static_cast<std::size_t>(k)])), high = std::max(high, s.promised(b, m[static_cast<std::size_t>(k)]));
      if (low == high) continue;  // whatever is done comes to the same
      s.set(b);
      s.think(looks);
      const auto c = s.choices();
      const bool good = s.promised(b, c.front().move) == high;
      int right = 0;
      for (int k = 0; k < n; k++) right += s.promised(b, m[static_cast<std::size_t>(k)]) == high;
      std::lock_guard lock(one);
      asked[all]++, kept[all] += good, guess[all] += static_cast<int>(luck() % static_cast<unsigned>(n)) < right;
      break;
    }
  });
  for (int k = 4; k <= stones; k++) std::printf("{\"stones\": %d, \"looks\": %d, \"asked\": %d, \"kept\": %.4f, \"by_chance\": %.4f}\n", k, looks, asked[k], static_cast<double>(kept[k]) / asked[k], static_cast<double>(guess[k]) / asked[k]);
  return 0;
}

int speed(char** a) {
  const Net net = Net::read(a[0]);
  std::mt19937 luck(1);
  Board b;
  float p[MOVES], s = 0;
  const auto t = std::chrono::steady_clock::now();
  const int many = 20000;
  for (int k = 0; k < many; k++) {
    std::array<std::uint8_t, MOVES> m;
    if (b.over()) b = Board{};
    const int n = b.moves(m);
    s += net(b, p);
    b.play(m[luck() % static_cast<unsigned>(n)]);
  }
  std::printf("%.0f boards a second (%g)\n", many / std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), static_cast<double>(s));
  return 0;
}

}  // namespace

int main(int n, char** a) {
  const std::string what = n > 1 ? a[1] : "";
  if (what == "self" && n == 7) return self(a + 2);
  if (what == "match" && n == 7) return match(a + 2);
  if (what == "speed" && n == 3) return speed(a + 2);
  if (what == "judge" && n == 5) return judge(a + 2);
  if (what == "exam" && n == 7) return exam(a + 2);
  if (what == "size") return std::printf("%zu\n", Net::size()), 0;
  std::fputs("play self NET GAMES LOOKS SEED FILE | match A B GAMES LOOKS SEED | judge NET BOARDS OUT | exam NET TABLES STONES LOOKS MANY | speed NET | size\n", stderr);
  return 2;
}
