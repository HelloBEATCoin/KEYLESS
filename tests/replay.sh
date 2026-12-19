#!/bin/bash
set -euo pipefail
ulimit -c 0
cmake --build out --target replay -j2
OPENBLAS_NUM_THREADS=1 python tests/eval.py "$1" >reports/eval.txt
