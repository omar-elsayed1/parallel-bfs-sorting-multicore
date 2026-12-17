#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
bash scripts/setup.sh
python3 scripts/run.py "$@"
python3 scripts/analyze.py
