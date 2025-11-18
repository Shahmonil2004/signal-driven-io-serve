#!/usr/bin/env bash
set -euo pipefail
PORT=${1:-9000}

make >/dev/null
./sigio_server "$PORT" & srv=$!
sleep 0.3

printf "hello from demo 1\n" | nc 127.0.0.1 "$PORT"
printf "hello from demo 2\n" | nc 127.0.0.1 "$PORT"

kill $srv 2>/dev/null || true
wait $srv 2>/dev/null || true
echo "demo ok"
