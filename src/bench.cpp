#include <sys/resource.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include "bfs.hpp"
#include "sort.hpp"

static long peak_kb() { rusage r; getrusage(RUSAGE_SELF, &r); return r.ru_maxrss; }
static std::map<std::string, std::string> opt;
static std::string get(const std::string& k, const std::string& def) { return opt.count(k) ? opt[k] : def; }

static int32_t pick_source(const Graph& g, uint64_t seed) {
  std::mt19937_64 rng(seed);
  int32_t s;
  do s = int32_t(rng() % g.n); while (g.deg(s) == 0);
  return s;
}
static void row(const std::string& kind, const std::string& inst, const std::string& algo,
                int rep, double sec, long long work, double imb) {
  std::printf("%s,%s,%s,%d,%d,%.9f,%lld,%.4f,%ld\n", kind.c_str(), inst.c_str(), algo.c_str(),
              omp_get_max_threads(), rep, sec, work, imb, peak_kb());
}

static int run_tests() {
  int fail = 0;
  for (int t : {1, 2, 4, 8}) {
    omp_set_num_threads(t);
    for (uint64_t seed = 1; seed <= 20; ++seed) {
      Graph g = kronecker(4 + seed % 8, seed);
      int32_t s = pick_source(g, seed);
      std::vector<int32_t> ref, d;
      bfs_seq(g, s, ref);
      for (bool dir : {false, true})
        for (bool st : {false, true})
          for (int alpha : {1, 15, 1000000}) {
            bfs_par(g, s, d, dir, st, alpha, 18);
            if (d != ref) { std::fprintf(stderr, "BFS mismatch t=%d seed=%llu\n", t, (unsigned long long)seed); ++fail; }
          }
    }
    for (const char* dist : {"uniform", "skewed", "nearly", "dups"})
      for (size_t n : {0, 1, 2, 17, 1000, 100003}) {
        auto in = make_keys(n, dist, 7), ref = in;
        std::sort(ref.begin(), ref.end());
        auto chk = [&](const std::vector<Key>& r, const char* w) { if (r != ref) { std::fprintf(stderr, "FAIL %s %s n=%zu t=%d\n", w, dist, n, t); ++fail; } };
        auto a = in; merge_sort(a, 64, true);  chk(a, "merge");
        a = in; merge_sort(a, 64, false); chk(a, "merge_serialmerge");
        a = in; sample_sort(a, 32); chk(a, "sample");
        a = in; __gnu_parallel::sort(a.begin(), a.end()); chk(a, "gnu");
        a = in; ips4o::parallel::sort(a.begin(), a.end()); chk(a, "ips4o");
      }
  }
  std::printf("%s (%d failures)\n", fail ? "TESTS FAILED" : "ALL TESTS PASSED", fail);
  return fail ? 1 : 0;
}

int main(int argc, char** argv) {
  if (argc < 2) { std::cerr << "usage: bench test|bfs|sort|stream|export [--key value]\n"; return 1; }
  const std::string cmd = argv[1];
  for (int i = 2; i + 1 < argc; i += 2) opt[argv[i] + 2] = argv[i + 1];
  omp_set_dynamic(0);
  if (cmd == "test") return run_tests();
  const int threads = std::stoi(get("threads", "1")), reps = std::stoi(get("reps", "5"));
  omp_set_num_threads(threads);
  const std::string algo = get("algo", "seq");

  if (cmd == "export") {            // writes the edge list for GAP, prints the BFS source
    Graph g = make_graph(get("graph", "kron:16:1"));
    std::FILE* f = std::fopen(get("out", "g.el").c_str(), "w");
    for (int32_t u = 0; u < g.n; ++u)
      for (int64_t i = g.off[u]; i < g.off[u + 1]; ++i)
        if (u < g.adj[i]) std::fprintf(f, "%d %d\n", u, g.adj[i]);
    std::fclose(f);
    std::printf("%d\n", pick_source(g, 42));
  } else if (cmd == "bfs") {
    const std::string spec = get("graph", "kron:16:1");
    Graph g = make_graph(spec);
    int32_t s = pick_source(g, 42);
    int alpha = std::stoi(get("alpha", "15")), beta = std::stoi(get("beta", "18"));
    std::vector<int32_t> ref, d;
    bfs_seq(g, s, ref);
    for (int r = -1; r < reps; ++r) {          // r = -1 is the warm-up
      double t0 = omp_get_wtime();
      BfsStats st = algo == "seq" ? bfs_seq(g, s, d)
                  : bfs_par(g, s, d, algo.rfind("do", 0) == 0, algo.find("static") != std::string::npos, alpha, beta);
      double sec = omp_get_wtime() - t0;
      if (d != ref) { std::cerr << "WRONG RESULT\n"; return 2; }
      if (r >= 0) row("bfs", spec, algo, r, sec, st.edges, st.imbalance);
    }
  } else if (cmd == "sort") {
    size_t n = std::stoull(get("n", "1000000"));
    std::string dist = get("dist", "uniform");
    uint64_t seed = std::stoull(get("seed", "1"));
    auto in = make_keys(n, dist, seed), a = in;
    size_t cut = std::stoull(get("cutoff", "4096"));
    int over = std::stoi(get("oversample", "32"));
    for (int r = -1; r < reps; ++r) {
      a = in;
      double imb = 1.0, t0 = omp_get_wtime();
      if (algo == "std") std::sort(a.begin(), a.end());
      else if (algo == "merge") merge_sort(a, cut, true);
      else if (algo == "merge_serialmerge") merge_sort(a, cut, false);
      else if (algo == "sample") imb = sample_sort(a, over);
      else if (algo == "gnu") __gnu_parallel::sort(a.begin(), a.end());
      else if (algo == "ips4o") ips4o::parallel::sort(a.begin(), a.end());
      else { std::cerr << "unknown algorithm\n"; return 1; }
      double sec = omp_get_wtime() - t0;
      if (!std::is_sorted(a.begin(), a.end())) { std::cerr << "NOT SORTED\n"; return 2; }
      if (r >= 0) row("sort", dist + ":" + std::to_string(n) + ":" + std::to_string(seed), algo, r, sec, (long long)n, imb);
    }
  } else if (cmd == "stream") {     // memory bandwidth (triad); work = bytes moved
    const size_t n = 1 << 25;
    double *a = new double[n], *b = new double[n], *c = new double[n];
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < n; ++i) { a[i] = 0; b[i] = 1; c[i] = 2; }
    for (int r = -1; r < reps; ++r) {
      double t0 = omp_get_wtime();
      #pragma omp parallel for schedule(static)
      for (size_t i = 0; i < n; ++i) a[i] = b[i] + 3.0 * c[i];
      double sec = omp_get_wtime() - t0;
      if (a[n / 2] != 7.0) return 2;
      if (r >= 0) row("stream", "triad", "triad", r, sec, (long long)(n * 24), 1.0);
    }
    delete[] a; delete[] b; delete[] c;
  }
  return 0;
}
