// Search as AlphaZero does it: a tree that grows where the network and what has been seen so far point, and no play
// to the end by chance.
#pragma once
#include <algorithm>
#include <random>

#include "net.hpp"
#include "tables.hpp"

namespace siga {

struct Choice {
  int move;
  int visits;
  float value;  // for the player who chooses
};

class Search {
 public:
  explicit Search(const Net& net, std::uint64_t seed = 1) : net_(net), luck_(seed) {}

  // With tables, boards of few stones are not guessed at. Of what can be done from such a board, only what keeps the
  // most that can still be had is looked at; how to get there in good time is left to the search. This holds while
  // enough quiet moves are left for the tables to be true, which is twenty for six stones.
  void trust(const Tables* t, int stones, int quiet) { tables_ = t, few_ = stones, calm_ = quiet; }

  // Start from a board. If it is a child of the last root, what was learned below it is kept.
  void set(const Board& b) {
    nodes_.clear();
    nodes_.push_back({b, 0, 0, -1});
    root_ = 0;
  }

  void follow(int move) {
    const Node& r = nodes_[root_];
    for (int e = r.first; e < r.first + r.many; e++)
      if (edges_[e].move == move && edges_[e].to >= 0) {
        root_ = edges_[e].to;
        return;
      }
    Board b = r.board;
    b.play(move);
    nodes_.clear();
    edges_.clear();
    nodes_.push_back({b, 0, 0, -1});
    root_ = 0;
  }

  const Board& board() const { return nodes_[root_].board; }

  // Look `many` more times. `noise` mixes chance into the first choice, so that play against oneself is not always the same.
  void think(int many, bool noise = false) {
    const Board& now = nodes_[root_].board;
    const bool told = known(now, few_);
    // Below a board that is itself in the tables, only those that have lost a stone since are taken from them.
    // Otherwise every way that keeps what can be had would seem as good, and nothing would ever be done.
    below_ = told ? std::popcount(now.mine | now.theirs) - 1 : few_;
    if (nodes_[root_].many == 0) open(root_, true);
    if (told) narrow();
    if (noise) stir();
    for (int k = 0; k < many; k++) dive();
  }

  std::vector<Choice> choices() const {
    std::vector<Choice> out;
    const Node& r = nodes_[root_];
    for (int e = r.first; e < r.first + r.many; e++)
      out.push_back({edges_[e].move, edges_[e].visits, edges_[e].visits ? edges_[e].sum / static_cast<float>(edges_[e].visits) : 0});
    std::sort(out.begin(), out.end(), [](const Choice& a, const Choice& b) { return a.visits > b.visits; });
    return out;
  }

  float value() const {
    float s = 0;
    int n = 0;
    for (const Choice& c : choices()) s += c.value * static_cast<float>(c.visits), n += c.visits;
    return n ? s / static_cast<float>(n) : nodes_[root_].value;
  }

  std::mt19937_64& luck() { return luck_; }

  // What the tables say of doing `move`, for the player who does it.
  int promised(const Board& b, int move) const {
    Board c = b;
    c.play(move);
    int v;
    if (c.over()) {
      v = c.result();
    } else if (c.chain >= 0) {
      std::array<std::uint8_t, MOVES> can;
      v = -1;
      for (int n = c.moves(can), k = 0; k < n; k++) v = std::max(v, promised(c, can[k]));
    } else {
      v = (*tables_)(c.mine, c.theirs);
    }
    return c.who == b.who ? v : -v;
  }

 private:
  struct Edge {
    float share, sum;  // sum of values for the player who chooses here
    int visits, to;
    std::uint8_t move;
  };
  struct Node {
    Board board;
    int first, many;
    float value;  // above 1 until it has been looked at
    Node(const Board& b, int f, int m, float) : board(b), first(f), many(m), value(2) {}
  };
  const Net& net_;
  std::mt19937_64 luck_;
  std::vector<Node> nodes_;
  std::vector<Edge> edges_;
  int root_ = 0;
  const Tables* tables_ = nullptr;
  int few_ = 0, calm_ = 0;
  int below_ = 0;  // boards below the root with so many stones are taken from the tables

  bool known(const Board& b, int stones) const {
    return tables_ && !b.laying() && b.chain < 0 && b.quiet <= calm_ && std::popcount(b.mine | b.theirs) <= stones;
  }

  void narrow() {
    Node& r = nodes_[root_];
    int best = -1;
    std::vector<int> v;
    for (int e = r.first; e < r.first + r.many; e++) v.push_back(promised(r.board, edges_[e].move)), best = std::max(best, v.back());
    int kept = r.first;
    float sum = 0;
    for (int e = r.first; e < r.first + r.many; e++)
      if (v[static_cast<std::size_t>(e - r.first)] == best) sum += edges_[e].share, edges_[kept++] = edges_[e];
    r.many = kept - r.first;
    for (int e = r.first; e < kept; e++) edges_[e].share /= sum;
  }

  void open(int n, bool root = false) {
    const Board b = nodes_[n].board;
    if (b.over()) {
      nodes_[n].value = static_cast<float>(b.result());
      nodes_[n].many = 0;
      return;
    }
    if (!root && known(b, below_)) {
      nodes_[n].value = static_cast<float>(tables_->operator()(b.mine, b.theirs));
      return;
    }
    float p[MOVES];
    const float v = net_(b, p);
    std::array<std::uint8_t, MOVES> can;
    const int many = b.moves(can);
    float top = -1e9f, sum = 0;
    for (int k = 0; k < many; k++) top = std::max(top, p[can[k]]);
    for (int k = 0; k < many; k++) sum += p[can[k]] = std::exp(p[can[k]] - top);
    nodes_[n].value = v;
    nodes_[n].first = static_cast<int>(edges_.size());
    nodes_[n].many = many;
    for (int k = 0; k < many; k++) edges_.push_back({p[can[k]] / sum, 0, 0, -1, can[k]});
  }

  void stir() {
    Node& r = nodes_[root_];
    if (r.many < 2) return;
    std::gamma_distribution<float> g(10.f / static_cast<float>(r.many));
    std::vector<float> d(static_cast<std::size_t>(r.many));
    float s = 0;
    for (float& x : d) s += x = g(luck_);
    if (s <= 0) return;
    for (int k = 0; k < r.many; k++) edges_[r.first + k].share = 0.75f * edges_[r.first + k].share + 0.25f * d[static_cast<std::size_t>(k)] / s;
  }

  void dive() {
    int path[256], depth = 0, n = root_;
    while (true) {
      const Node& here = nodes_[n];
      if (here.value > 1 || here.many == 0 || depth == 255) break;
      int seen = 1;
      float mine = 0;
      for (int e = here.first; e < here.first + here.many; e++) seen += edges_[e].visits, mine += edges_[e].sum;
      // What has not been tried is taken to be a little worse than the board itself.
      const float unknown = (mine + here.value) / static_cast<float>(seen) - 0.2f;
      const float pull = 1.6f * std::sqrt(static_cast<float>(seen));
      int best = here.first;
      float most = -1e9f;
      for (int e = here.first; e < here.first + here.many; e++) {
        const Edge& x = edges_[e];
        const float q = x.visits ? x.sum / static_cast<float>(x.visits) : unknown;
        const float u = q + pull * x.share / static_cast<float>(1 + x.visits);
        if (u > most) most = u, best = e;
      }
      path[depth++] = best;
      if (edges_[best].to < 0) {
        Board b = here.board;
        b.play(edges_[best].move);
        edges_[best].to = static_cast<int>(nodes_.size());
        nodes_.push_back({b, 0, 0, -1});
      }
      n = edges_[best].to;
    }
    if (nodes_[n].value > 1) open(n);
    const float v = nodes_[n].value;
    const int whose = nodes_[n].board.who;
    int from = root_;
    for (int k = 0; k < depth; k++) {
      Edge& e = edges_[path[k]];
      e.visits++;
      e.sum += nodes_[from].board.who == whose ? v : -v;
      from = e.to;
    }
  }
};

}  // namespace siga
