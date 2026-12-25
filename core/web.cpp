// What a browser asks of the engine. Everything goes through numbers and three places in memory.
#include <memory>

#include "search.hpp"
using namespace siga;

#define ASKED(name) extern "C" __attribute__((export_name(#name)))

namespace {
std::vector<float> weights(Net::size());
std::unique_ptr<Net> net;
std::unique_ptr<Search> tree;
std::vector<std::uint8_t> ending;
Tables tables;
struct Said {
  std::int32_t move, visits;
  float value;
} said[MOVES];
bool ends = false;

Board board(Bits mine, Bits theirs, int laid, int chain, int quiet, int who) {
  Board b;
  b.mine = mine, b.theirs = theirs;
  b.laid = static_cast<std::int8_t>(laid), b.chain = static_cast<std::int8_t>(chain);
  b.quiet = static_cast<std::int8_t>(quiet), b.who = static_cast<std::int8_t>(who);
  return b;
}
}  // namespace

// Where the network is to be put, and that it is there.
ASKED(net_place) float* net_place() { return weights.data(); }
ASKED(net_size) int net_size() { return static_cast<int>(weights.size()); }
ASKED(net_ready) void net_ready() { net = std::make_unique<Net>(weights); }

// The same for the endings of so many stones.
ASKED(ends_place) std::uint8_t* ends_place(int stones) {
  std::size_t n = 0;
  Tables::each(stones, [&](int a, int b) { n += Tables::bytes(a, b); });
  ending.resize(n);
  return ending.data();
}
ASKED(ends_size) int ends_size() { return static_cast<int>(ending.size()); }
ASKED(ends_ready) void ends_ready(int stones) {
  auto at = ending.begin();
  Tables::each(stones, [&](int a, int b) {
    const auto n = static_cast<std::ptrdiff_t>(Tables::bytes(a, b));
    tables.keep(a, b, {at, at + n});
    at += n;
  });
  ending = {};
  ends = true;
}
// What perfect play makes of a board that has just lost a stone, for whose turn it is.
ASKED(truth) int truth(Bits mine, Bits theirs) { return tables(mine, theirs); }

ASKED(start) void start(Bits mine, Bits theirs, int laid, int chain, int quiet, int who, int seed) {
  tree = std::make_unique<Search>(*net, static_cast<std::uint64_t>(seed));
  if (ends) tree->trust(&tables, 6, QUIET - 20);
  tree->set(board(mine, theirs, laid, chain, quiet, who));
}
ASKED(think) void think(int looks) { tree->think(looks); }
// How many things can be done from here. Each is at `said_place`: what, how often it was looked at, how good it seems.
ASKED(choices) int choices() {
  int n = 0;
  for (const Choice& c : tree->choices()) said[n++] = {c.move, c.visits, c.value};
  return n;
}
ASKED(said_place) Said* said_place() { return said; }
ASKED(value) float value() { return tree->value(); }

// The rules, for the tests to hold the page's own against.
ASKED(can) int can(Bits mine, Bits theirs, int laid, int chain, int quiet, int who) {
  std::array<std::uint8_t, MOVES> m;
  const int n = board(mine, theirs, laid, chain, quiet, who).moves(m);
  for (int k = 0; k < n; k++) said[k].move = m[static_cast<std::size_t>(k)];
  return n;
}
ASKED(after) std::int32_t* after(Bits mine, Bits theirs, int laid, int chain, int quiet, int who, int move) {
  static std::int32_t out[7];
  Board b = board(mine, theirs, laid, chain, quiet, who);
  b.play(move);
  const std::int32_t all[7] = {static_cast<std::int32_t>(b.mine), static_cast<std::int32_t>(b.theirs), b.laid, b.chain, b.quiet, b.who, b.over()};
  std::copy(all, all + 7, out);
  return out;
}
