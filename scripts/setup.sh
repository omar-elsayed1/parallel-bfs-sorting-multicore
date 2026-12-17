#!/usr/bin/env bash
# Fetches pinned libraries (and SNAP graphs), then builds. Needs g++, libtbb-dev, git, curl, gzip, Linux.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party build data results
pin() { [ -d "third_party/$1" ] || git clone -q "$2" "third_party/$1"; git -C "third_party/$1" checkout -q "$3"; }
pin gapbs https://github.com/sbeamer/gapbs 941462c7c42e786e4e006a9211b0576ef78d23f7
python3 scripts/patch_gapbs.py
pin ips4o https://github.com/ips4o/ips4o 1ceaeda624fb098b0be499a26412af1654cdc8e6
if [ "${SKIP_DATA:-0}" != 1 ]; then
  for g in com-amazon com-dblp com-youtube com-lj; do
    [ -f "data/$g.txt" ] && continue
    curl -fL "https://snap.stanford.edu/data/bigdata/communities/$g.ungraph.txt.gz" | gunzip > "data/$g.tmp"
    mv "data/$g.tmp" "data/$g.txt"
  done
fi
FLAGS="-O3 -march=native -fopenmp"
echo "g++ $FLAGS"
g++ -std=c++17 $FLAGS -Wall -Ithird_party/ips4o/include/ips4o -Ithird_party/ips4o/include src/bench.cpp -o build/bench -latomic -ltbb -pthread
g++ -std=c++17 $FLAGS -Ithird_party/gapbs/src third_party/gapbs/src/bfs.cc -o build/gap_bfs
