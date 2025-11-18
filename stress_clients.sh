#!/usr/bin/env bash
set -euo pipefail
PORT=${1:-9000}
N=${2:-20}

./sigio_server "$PORT" & srv=$!
sleep 1

for i in $(seq 1 "$N"); do
  ( echo "Client $i says hi" | nc -N 127.0.0.1 "$PORT" ) &
done
wait

kill $srv 2>/dev/null || true
wait $srv 2>/dev/null || true
echo "stress test completed with $N clients"

