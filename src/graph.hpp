#pragma once
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct Graph {                       // undirected graph in CSR form
  int32_t n = 0;
  std::vector<int64_t> off;
  std::vector<int32_t> adj;
  int64_t deg(int32_t v) const { return off[v + 1] - off[v]; }
};
using Edges = std::vector<std::pair<int32_t, int32_t>>;

inline Graph build(int32_t n, Edges e) {   // drops self-loops and duplicates
  for (auto& p : e) if (p.first > p.second) std::swap(p.first, p.second);
  std::sort(e.begin(), e.end());
  e.erase(std::unique(e.begin(), e.end()), e.end());
  Graph g; g.n = n; g.off.assign(n + 1, 0);
  for (auto& [u, v] : e) if (u != v) { g.off[u + 1]++; g.off[v + 1]++; }
  std::partial_sum(g.off.begin(), g.off.end(), g.off.begin());
  g.adj.resize(g.off[n]);
  std::vector<int64_t> pos(g.off.begin(), g.off.end() - 1);
  for (auto& [u, v] : e) if (u != v) { g.adj[pos[u]++] = v; g.adj[pos[v]++] = u; }
  return g;
}

// Graph500 Kronecker generator (A=.57, B=.19, C=.19, edge factor 16) with permuted labels
inline Graph kronecker(int scale, uint64_t seed) {
  const int32_t n = int32_t(1) << scale;
  std::mt19937_64 rng(seed);
  auto unit = [&] { return (rng() >> 11) * 0x1.0p-53; };
  std::vector<int32_t> perm(n);
  std::iota(perm.begin(), perm.end(), 0);
  for (int32_t i = n - 1; i > 0; --i) std::swap(perm[i], perm[rng() % (i + 1)]);
  Edges e(size_t(16) * n);
  for (auto& p : e) {
    int32_t u = 0, v = 0;
    for (int b = 0; b < scale; ++b) {
      double r = unit();
      int ub = r >= 0.76, vb = (r >= 0.57 && r < 0.76) || r >= 0.95;
      u |= ub << b; v |= vb << b;
    }
    p = {perm[u], perm[v]};
  }
  return build(n, std::move(e));
}

inline Graph load(const std::string& path) {   // SNAP text edge list
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path);
  std::unordered_map<int64_t, int32_t> id;
  auto get = [&](int64_t x) { return id.emplace(x, int32_t(id.size())).first->second; };
  Edges e; std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream s(line); int64_t a, b;
    if (s >> a >> b) { int32_t u = get(a); int32_t v = get(b); e.push_back({u, v}); }
  }
  return build(int32_t(id.size()), std::move(e));
}

// spec: kron:SCALE:SEED or file:PATH
inline Graph make_graph(const std::string& spec) {
  if (spec.rfind("file:", 0) == 0) return load(spec.substr(5));
  if (spec.rfind("kron:", 0) == 0) {
    auto c = spec.find(':', 5);
    return kronecker(std::stoi(spec.substr(5, c - 5)), std::stoull(spec.substr(c + 1)));
  }
  throw std::runtime_error("unknown graph spec " + spec);
}
