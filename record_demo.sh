#!/usr/bin/env bash
set -euo pipefail
PORT=${1:-9000}
OUT=${2:-demo_typescript}
script -q -c "bash -lc 'set -e; make; ./sigio_server $PORT & p=\$!; sleep 0.4; echo recorded-1 | nc -N 127.0.0.1 $PORT; echo recorded-2 | nc -N 127.0.0.1 $PORT; kill \$p; wait \$p 2>/dev/null || true; echo Demo complete.'" "$OUT"
echo "✅ Recording saved to $OUT"
