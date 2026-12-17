#pragma once
#include <omp.h>
#include <algorithm>
#include <cstdint>
#include <parallel/algorithm>
#include <random>
#include <string>
#include <vector>
#include "ips4o.hpp"

using Key = uint64_t;

inline std::vector<Key> make_keys(size_t n, const std::string& dist, uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::vector<Key> a(n);
  if (dist == "uniform") for (auto& x : a) x = rng();
  else if (dist == "skewed") for (auto& x : a) { uint64_t r = rng(); x = r >> (rng() % 64); }
  else if (dist == "dups") for (auto& x : a) x = rng() % 16;
  else if (dist == "nearly") {
    for (size_t i = 0; i < n; ++i) a[i] = i;
    for (size_t i = 0; i < n / 100; ++i) std::swap(a[rng() % n], a[rng() % n]);
  } else throw std::runtime_error("unknown distribution " + dist);
  return a;
}

// Merge [a,a+na) and [b,b+nb) into out; splits the larger run to recurse in parallel
inline void pmerge(const Key* a, size_t na, const Key* b, size_t nb, Key* out, size_t cut, bool par) {
  if (!par || na + nb <= cut) { std::merge(a, a + na, b, b + nb, out); return; }
  if (na < nb) { std::swap(a, b); std::swap(na, nb); }
  size_t ma = na / 2, mb = std::lower_bound(b, b + nb, a[ma]) - b;
  #pragma omp task
  pmerge(a, ma, b, mb, out, cut, par);
  pmerge(a + ma, na - ma, b + mb, nb - mb, out + ma + mb, cut, par);
  #pragma omp taskwait
}

// Result goes to buf if to_buf, otherwise stays in a
inline void msort(Key* a, Key* buf, size_t n, bool to_buf, size_t cut, bool par_merge) {
  if (n <= cut) {
    std::sort(a, a + n);
    if (to_buf) std::copy(a, a + n, buf);
    return;
  }
  size_t m = n / 2;
  #pragma omp task
  msort(a, buf, m, !to_buf, cut, par_merge);
  msort(a + m, buf + m, n - m, !to_buf, cut, par_merge);
  #pragma omp taskwait
  Key* src = to_buf ? a : buf;
  pmerge(src, m, src + m, n - m, to_buf ? buf : a, cut, par_merge);
}

inline void merge_sort(std::vector<Key>& a, size_t cut, bool par_merge) {
  std::vector<Key> buf(a.size());
  #pragma omp parallel
  #pragma omp single
  msort(a.data(), buf.data(), a.size(), false, std::max<size_t>(cut, 2), par_merge);
}

// Sample sort. Returns largest bucket / mean bucket size (load imbalance)
inline double sample_sort(std::vector<Key>& a, int oversample) {
  const size_t n = a.size();
  const int T = omp_get_max_threads(), B = 8 * T;
  if (n < size_t(B) * oversample) { std::sort(a.begin(), a.end()); return 1.0; }
  std::mt19937_64 rng(12345);
  std::vector<Key> s(size_t(B) * oversample), split(B - 1), out(n);
  for (auto& x : s) x = a[rng() % n];
  std::sort(s.begin(), s.end());
  for (int i = 1; i < B; ++i) split[i - 1] = s[size_t(i) * oversample];
  std::vector<std::vector<size_t>> cnt(T, std::vector<size_t>(B, 0));
  std::vector<size_t> start(B + 1, 0);
  auto bucket = [&](Key x) { return std::upper_bound(split.begin(), split.end(), x) - split.begin(); };
  #pragma omp parallel num_threads(T)
  {
    const int t = omp_get_thread_num(), nt = omp_get_num_threads();
    const size_t lo = n * t / nt, hi = n * (t + 1) / nt;
    for (size_t i = lo; i < hi; ++i) cnt[t][bucket(a[i])]++;
    #pragma omp barrier
    #pragma omp single
    {
      size_t sum = 0;
      for (int b = 0; b < B; ++b) {
        start[b] = sum;
        for (int q = 0; q < T; ++q) { size_t c = cnt[q][b]; cnt[q][b] = sum; sum += c; }
      }
      start[B] = sum;
    }
    for (size_t i = lo; i < hi; ++i) out[cnt[t][bucket(a[i])]++] = a[i];
    #pragma omp barrier   // all keys must be placed before any bucket is sorted
    #pragma omp for schedule(dynamic, 1)
    for (int b = 0; b < B; ++b) std::sort(out.begin() + start[b], out.begin() + start[b + 1]);
  }
  a.swap(out);
  size_t mx = 0;
  for (int b = 0; b < B; ++b) mx = std::max(mx, start[b + 1] - start[b]);
  return double(mx) * B / double(n);
}
