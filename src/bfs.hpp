#pragma once
#include <omp.h>
#include "graph.hpp"

struct BfsStats { int64_t edges = 0; double imbalance = 1.0; };

// Textbook sequential BFS (also the correctness reference)
inline BfsStats bfs_seq(const Graph& g, int32_t s, std::vector<int32_t>& d) {
  d.assign(g.n, -1); d[s] = 0;
  std::vector<int32_t> q{s}; q.reserve(g.n);
  BfsStats st;
  for (size_t h = 0; h < q.size(); ++h) {
    int32_t u = q[h];
    for (int64_t i = g.off[u]; i < g.off[u + 1]; ++i) {
      int32_t v = g.adj[i]; st.edges++;
      if (d[v] < 0) { d[v] = d[u] + 1; q.push_back(v); }
    }
  }
  return st;
}

// Level-synchronous parallel BFS. direction_opt enables Beamer's bottom-up steps.
inline BfsStats bfs_par(const Graph& g, int32_t s, std::vector<int32_t>& d,
                        bool direction_opt, bool static_sched, int alpha, int beta) {
  omp_set_schedule(static_sched ? omp_sched_static : omp_sched_dynamic, static_sched ? 0 : 64);
  d.assign(g.n, -1); d[s] = 0;
  std::vector<int32_t> frontier{s};
  std::vector<uint8_t> front, next;
  const int T = omp_get_max_threads();
  std::vector<std::vector<int32_t>> local(T);
  std::vector<int64_t> work(T);
  int64_t unexplored = int64_t(g.adj.size()), total = 0, sum_max = 0;
  size_t prev = 0;
  bool bottom_up = false;
  for (int level = 0; !frontier.empty(); ++level) {
    int64_t mf = 0;
    for (int32_t v : frontier) mf += g.deg(v);
    unexplored -= mf;
    if (direction_opt) {
      if (!bottom_up && mf > unexplored / alpha) bottom_up = true;
      else if (bottom_up && int64_t(frontier.size()) < g.n / beta && frontier.size() < prev) bottom_up = false;
    }
    prev = frontier.size();
    std::fill(work.begin(), work.end(), 0);
    if (bottom_up) { front.assign(g.n, 0); for (int32_t v : frontier) front[v] = 1; }
    #pragma omp parallel
    {
      int t = omp_get_thread_num();
      auto& out = local[t]; out.clear();
      int64_t w = 0;
      if (bottom_up) {
        #pragma omp for schedule(runtime) nowait
        for (int32_t v = 0; v < g.n; ++v) {
          if (d[v] >= 0) continue;
          for (int64_t i = g.off[v]; i < g.off[v + 1]; ++i) {
            ++w;
            if (front[g.adj[i]]) { d[v] = level + 1; out.push_back(v); break; }
          }
        }
      } else {
        #pragma omp for schedule(runtime) nowait
        for (size_t k = 0; k < frontier.size(); ++k) {
          int32_t u = frontier[k];
          for (int64_t i = g.off[u]; i < g.off[u + 1]; ++i) {
            int32_t v = g.adj[i]; ++w;
            if (__atomic_load_n(&d[v], __ATOMIC_RELAXED) < 0 &&
                __sync_bool_compare_and_swap(&d[v], -1, level + 1))
              out.push_back(v);
          }
        }
      }
      work[t] = w;
    }
    int64_t level_sum = 0, level_max = 0;
    for (int64_t w : work) { level_sum += w; level_max = std::max(level_max, w); }
    total += level_sum; sum_max += level_max;
    frontier.clear();
    for (auto& l : local) { frontier.insert(frontier.end(), l.begin(), l.end()); l.clear(); }
  }
  return {total, total ? double(sum_max) * T / double(total) : 1.0};
}
